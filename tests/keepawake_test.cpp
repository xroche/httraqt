// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// keepAwakeStart() must hold one request until keepAwakeStop(). On Linux and macOS, the system's list must show it.

#include <cstdio>
#include <cstdlib>
#include <QCoreApplication>
#include "keepawake.h"
#if defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
#include <unistd.h>
#endif
#ifdef Q_OS_MACOS
#include <IOKit/pwr_mgt/IOPMLib.h>
#endif
#ifdef Q_OS_LINUX
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#endif

namespace
{
[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: %s\n", why);
    std::fflush(nullptr);
    std::_Exit(1);
}

/// How many requests does the system list for this process, or -1 where it cannot tell?
int listed()
{
#ifdef Q_OS_LINUX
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

/// Does logind refuse every program here, as in a remote or headless session? Then the test cannot run.
bool loginRefusesAll()
{
#ifdef Q_OS_LINUX
    QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.login1", "/org/freedesktop/login1",
                        "org.freedesktop.login1.Manager", "Inhibit");
    call << QString("sleep:idle") << QString("keepawake_test") << QString("probe") << QString("block");
    const QDBusMessage reply = QDBusConnection::systemBus().call(call);
    return reply.type() == QDBusMessage::ErrorMessage
           && (reply.errorName() == "org.freedesktop.DBus.Error.AccessDenied" || !QDBusConnection::systemBus().isConnected());
#else
    return false;
#endif
}

void expectListed(int expected, const char *why)
{
    const int n = listed();

    if (n >= 0 && n != expected) {
        fail(why);
    }
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    if (!keepAwakeStart()) {
        if (loginRefusesAll()) {
            std::printf("SKIP: logind refuses inhibitors in this session\n");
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
