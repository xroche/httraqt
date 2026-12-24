// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// keepAwakeStart() must hold one request until keepAwakeStop(). On Linux and macOS, the system's list must show it.
// On Linux, "keepawake_test gnome" or "keepawake_test pm" serves a fake desktop service and checks the cookie round trip.

#include <cstdio>
#include <cstdlib>
#include <QCoreApplication>
#include <QThread>
#include "keepawake.h"
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif
#ifdef Q_OS_MACOS
#include <IOKit/pwr_mgt/IOPMLib.h>
#endif
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) // as CMake picks keepawake_linux.cpp
#define LOGIND
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QMutex>
#include <QMutexLocker>
#endif

namespace
{
[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: %s\n", why);
    std::fflush(nullptr);
    std::_Exit(1);
}

#ifdef LOGIND
/// Is @p service on the session bus? keepAwakeStart() then may use it rather than logind.
bool onSessionBus(const char *service)
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    return bus.isConnected() && bus.interface()->isServiceRegistered(service);
}
#endif

/// How many requests does the system list for this process, or -1 where it cannot tell?
int listed()
{
#ifdef LOGIND
    if (onSessionBus("org.gnome.SessionManager") || onSessionBus("org.freedesktop.PowerManagement")) {
        return -1; // the desktop may hold the request, and it keeps its own list
    }

    const QDBusMessage reply = QDBusConnection::systemBus().call(QDBusMessage::createMethodCall(
                                   "org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager", "ListInhibitors"));

    if (reply.type() != QDBusMessage::ReplyMessage) {
        fail("cannot list the logind inhibitors");
    }

    const QDBusArgument list = reply.arguments().value(0).value<QDBusArgument>();
    int count = 0;
    list.beginArray();

    while (!list.atEnd()) {
        QString what, who, why, mode;
        uint uid = 0, pid = 0;
        list.beginStructure();
        list >> what >> who >> why >> mode >> uid >> pid;
        list.endStructure();
        count += who == "HTTraQt" && pid == uint(getpid());
    }

    list.endArray();
    return count;
#elif defined(Q_OS_MACOS)
    CFDictionaryRef byPid = nullptr;

    if (IOPMCopyAssertionsByProcess(&byPid) != kIOReturnSuccess || byPid == nullptr) {
        fail("cannot list the power assertions");
    }

    const int pid = getpid();
    CFNumberRef key = CFNumberCreate(nullptr, kCFNumberIntType, &pid);
    CFArrayRef mine = static_cast<CFArrayRef>(CFDictionaryGetValue(byPid, key));
    int count = 0;

    for (CFIndex i = 0; mine != nullptr && i < CFArrayGetCount(mine); i++) {
        CFDictionaryRef assertion = static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(mine, i));
        CFStringRef name = static_cast<CFStringRef>(CFDictionaryGetValue(assertion, CFSTR(kIOPMAssertionNameKey)));
        count += name != nullptr && CFStringCompare(name, CFSTR("HTTraQt: a mirror is running"), 0) == kCFCompareEqualTo;
    }

    CFRelease(key);
    CFRelease(byPid);
    return count;
#else
    return -1;
#endif
}

/// Is there no way to ask, as in a remote or headless session? Then the test cannot run.
bool noWayToAsk()
{
#ifdef LOGIND
    QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.login1", "/org/freedesktop/login1",
                        "org.freedesktop.login1.Manager", "Inhibit");
    call << QString("sleep") << QString("keepawake_test") << QString("probe") << QString("block");
    const QDBusMessage reply = QDBusConnection::systemBus().call(call);
    return reply.type() != QDBusMessage::ReplyMessage && !onSessionBus("org.gnome.SessionManager")
           && !onSessionBus("org.freedesktop.PowerManagement");
#else
    return false;
#endif
}

// The system may drop a request a moment after it is released, so poll for 2 s.
void expectListed(int expected, const char *why)
{
    for (int tries = 0; tries < 20; tries++) {
        const int n = listed();

        if (n < 0 || n == expected) {
            return;
        }

        QThread::msleep(100);
    }

    fail(why);
}

#ifdef LOGIND
/// A fake GNOME SessionManager or freedesktop PowerManagement that records every call it gets.
class FakeDesktop : public QDBusVirtualObject
{
public:
    explicit FakeDesktop(bool gnome) : gnome(gnome) {}

    QString introspect(const QString &) const override
    {
        return QString();
    }

    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        QMutexLocker lock(&mutex);
        const QString method = message.member();

        if (method == "Inhibit") {
            const QVariantList args = message.arguments();

            if (args.value(0).toString() == "HTTraQt" && (!gnome || args.value(3).toUInt() == 4)) { // 4 blocks suspend
                held.append(++lastCookie);
            } else {
                bad++;
            }

            connection.send(message.createReply(QVariant::fromValue(lastCookie)));
            return true;
        }

        if (method == (gnome ? "Uninhibit" : "UnInhibit")) {
            if (!held.removeOne(message.arguments().value(0).toUInt())) {
                bad++; // an unknown or already released cookie
            }

            connection.send(message.createReply());
            return true;
        }

        bad++;
        return false;
    }

    /// Does it hold exactly @p count requests, with no wrong call so far?
    bool holds(int count)
    {
        QMutexLocker lock(&mutex);
        return bad == 0 && held.size() == count;
    }

    /// How many requests has it granted?
    uint granted()
    {
        QMutexLocker lock(&mutex);
        return lastCookie;
    }

private:
    const bool gnome;
    QMutex mutex;
    QList<uint> held;
    uint lastCookie = 0;
    int bad = 0;
};

/// Runs start and stop against the fake, which answers on its own thread and its own bus connection.
int testFake(bool gnome)
{
    const QString service = gnome ? "org.gnome.SessionManager" : "org.freedesktop.PowerManagement";
    const QString path = gnome ? "/org/gnome/SessionManager" : "/org/freedesktop/PowerManagement/Inhibit";
    QThread thread;
    thread.start();
    FakeDesktop fake(gnome);
    fake.moveToThread(&thread);
    QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "fake");

    if (!bus.isConnected() || !bus.registerService(service) || !bus.registerVirtualObject(path, &fake)) {
        fail("cannot serve the fake on the session bus");
    }

    if (!keepAwakeStart() || !keepAwakeStart() || !fake.holds(1) || fake.granted() != 1) {
        fail("two starts do not hold exactly one request");
    }

    keepAwakeStop();
    keepAwakeStop();

    if (!fake.holds(0)) {
        fail("stop did not hand back the cookie once");
    }

    if (!keepAwakeStart() || !fake.holds(1) || fake.granted() != 2) {
        fail("no new request after a stop");
    }

    keepAwakeStop();

    if (!fake.holds(0)) {
        fail("the second cookie was not handed back");
    }

    bus.unregisterObject(path);
    QDBusConnection::disconnectFromBus("fake");
    thread.quit();
    thread.wait();
    std::printf("keepawake: %s cookie round trip passed\n", gnome ? "GNOME" : "PowerManagement");
    return 0;
}
#endif
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
#ifdef LOGIND

    if (argc > 1) {
        const QString which = argv[1];

        if (which != "gnome" && which != "pm") {
            fail("the argument must be gnome or pm");
        }

        return testFake(which == "gnome");
    }

#endif

    if (!keepAwakeStart()) {
        if (noWayToAsk()) {
            std::printf("SKIP: no desktop session, and logind refuses inhibitors here\n");
            return 77;
        }

        fail("the system refused the request");
    }

    if (!keepAwakeStart()) {
        fail("a second start dropped the request");
    }

    expectListed(1, "the system does not list exactly one HTTraQt request");
    keepAwakeStop();
    expectListed(0, "the request outlived keepAwakeStop()");
    keepAwakeStop();

    if (!keepAwakeStart()) {
        fail("no request after a stop");
    }

    expectListed(1, "a restart is not listed");
    keepAwakeStop();
    std::printf("keepawake: all checks passed\n");
    return 0;
}
