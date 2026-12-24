// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <unistd.h>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusUnixFileDescriptor>
#include "keepawake.h"

namespace
{
enum class Holder { None, Gnome, Logind, PowerManagement };

Holder holder = Holder::None;
uint cookie = 0; // GNOME and PowerManagement hand back a cookie
int inhibitor = -1; // logind keeps its lock while this descriptor stays open

QDBusMessage call(const QDBusConnection &bus, const QString &service, const QString &path, const QString &interface,
                  const QString &method, const QVariantList &args)
{
    QDBusMessage message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(args);
    return bus.call(message, QDBus::Block, 2000); // ms, so a stuck bus cannot freeze the window
}

bool replied(const QDBusMessage &reply)
{
    return reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty();
}
}

// As qBittorrent does: GNOME's session manager, then systemd-logind, then KDE's PowerManagement.
bool keepAwakeStart()
{
    if (holder != Holder::None) {
        return true;
    }

    const QString who = "HTTraQt";
    const QString why = "A mirror is running";
    QDBusMessage reply = call(QDBusConnection::sessionBus(), "org.gnome.SessionManager", "/org/gnome/SessionManager",
                              "org.gnome.SessionManager", "Inhibit", {who, 0u, why, 4u}); // 4 blocks suspend

    if (replied(reply)) {
        cookie = reply.arguments().first().toUInt();
        holder = Holder::Gnome;
        return true;
    }

    reply = call(QDBusConnection::systemBus(), "org.freedesktop.login1", "/org/freedesktop/login1",
                 "org.freedesktop.login1.Manager", "Inhibit", {QString("sleep"), who, why, QString("block")});

    if (replied(reply)) {
        const QDBusUnixFileDescriptor fd = reply.arguments().first().value<QDBusUnixFileDescriptor>();
        inhibitor = fd.isValid() ? ::dup(fd.fileDescriptor()) : -1; // the reply closes its own copy

        if (inhibitor >= 0) {
            holder = Holder::Logind;
            return true;
        }
    }

    reply = call(QDBusConnection::sessionBus(), "org.freedesktop.PowerManagement", "/org/freedesktop/PowerManagement/Inhibit",
                 "org.freedesktop.PowerManagement.Inhibit", "Inhibit", {who, why});

    if (replied(reply)) {
        cookie = reply.arguments().first().toUInt();
        holder = Holder::PowerManagement;
        return true;
    }

    return false;
}

void keepAwakeStop()
{
    switch (holder) {
        case Holder::Gnome:
            call(QDBusConnection::sessionBus(), "org.gnome.SessionManager", "/org/gnome/SessionManager",
                 "org.gnome.SessionManager", "Uninhibit", {cookie});
            break;

        case Holder::Logind:
            ::close(inhibitor);
            inhibitor = -1;
            break;

        case Holder::PowerManagement:
            call(QDBusConnection::sessionBus(), "org.freedesktop.PowerManagement", "/org/freedesktop/PowerManagement/Inhibit",
                 "org.freedesktop.PowerManagement.Inhibit", "UnInhibit", {cookie});
            break;

        case Holder::None:
            break;
    }

    holder = Holder::None;
}
