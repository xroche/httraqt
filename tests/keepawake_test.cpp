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
#include <CoreFoundation/CoreFoundation.h>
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
        CFStringRef name = static_cast<CFStringRef>(CFDictionaryGetValue(assertion, kIOPMAssertionNameKey));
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
/// Fakes GNOME's session manager or freedesktop's PowerManagement, and counts the requests it holds.
class FakeDesktop : public QDBusVirtualObject
{
public:
    explicit FakeDesktop(bool isGnome) : gnome(isGnome) {}

    QString introspect(const QString &) const override
    {
        return QString();
    }

    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        QMutexLocker lock(&mutex);
        const QString method = message.member();
        const QVariantList args = message.arguments();

        // GNOME: Inhibit(app, xid, reason, flags). PowerManagement: Inhibit(app, reason).
        if (method == "Inhibit") {
            const bool good = message.signature() == (gnome ? "susu" : "ss") && args.value(0).toString() == "HTTraQt"
                              && !args.value(gnome ? 2 : 1).toString().isEmpty() && (!gnome || args.value(3).toUInt() == 4);

            if (good) {
                held.append(++lastCookie);
            } else {
                wrongCalls++;
            }

            connection.send(message.createReply(QVariant::fromValue(lastCookie)));
            return true;
        }

        if (method == (gnome ? "Uninhibit" : "UnInhibit")) { // the two services spell it differently
            if (message.signature() != "u" || !held.removeOne(args.value(0).toUInt())) {
                wrongCalls++;
            }

            connection.send(message.createReply());
            return true;
        }

        wrongCalls++;
        return false;
    }

    /// Does it hold exactly @p count requests, with no wrong call so far?
    bool holds(int count)
    {
        QMutexLocker lock(&mutex);
        return wrongCalls == 0 && held.size() == count;
    }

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
    int wrongCalls = 0;
};

/// The calls block, so the fakes answer on their own thread and bus connection.
int testFake(bool gnome)
{
    QThread thread;
    thread.start();
    FakeDesktop gnomeFake(true), powerFake(false);
    gnomeFake.moveToThread(&thread);
    powerFake.moveToThread(&thread);
    QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, "fake");
    FakeDesktop &fake = gnome ? gnomeFake : powerFake;

    // The GNOME run also serves PowerManagement, which must then get no call.
    if (!bus.isConnected() || !bus.registerService("org.freedesktop.PowerManagement")
            || !bus.registerVirtualObject("/org/freedesktop/PowerManagement/Inhibit", &powerFake)
            || (gnome && (!bus.registerService("org.gnome.SessionManager")
                          || !bus.registerVirtualObject("/org/gnome/SessionManager", &gnomeFake)))) {
        fail("cannot serve the fakes on the session bus");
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

    if (gnome && (!powerFake.holds(0) || powerFake.granted() != 0)) {
        fail("PowerManagement was asked although GNOME held the request");
    }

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
