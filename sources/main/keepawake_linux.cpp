// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <unistd.h>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#include "keepawake.h"

// systemd-logind keeps the inhibitor while this descriptor stays open.
static int inhibitor = -1;

bool keepAwakeStart()
{
    if (inhibitor >= 0) {
        return true;
    }

    QDBusMessage call = QDBusMessage::createMethodCall("org.freedesktop.login1", "/org/freedesktop/login1",
                        "org.freedesktop.login1.Manager", "Inhibit");
    call << QString("sleep:idle") << QString("HTTraQt") << QString("A mirror is running") << QString("block");
    const QDBusReply<QDBusUnixFileDescriptor> reply = QDBusConnection::systemBus().call(call, QDBus::Block, 2000); // ms, so a stuck bus cannot freeze the window

    if (reply.isValid() && reply.value().isValid()) {
        inhibitor = ::dup(reply.value().fileDescriptor()); // the reply closes its own copy
    }

    return inhibitor >= 0;
}

void keepAwakeStop()
{
    if (inhibitor >= 0) {
        ::close(inhibitor);
        inhibitor = -1;
    }
}
