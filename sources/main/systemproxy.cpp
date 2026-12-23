// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/systemproxy.h"
#include <QRegularExpression>
#include <QStringList>

#ifdef Q_OS_WIN
#include <QSettings>
#endif

namespace
{
// Splits "[login[:pass]@]host[:port]", where an IPv6 host is in brackets.
SystemProxy splitPort(const QString &authority)
{
    const int at = authority.lastIndexOf('@');
    const int colon = authority.lastIndexOf(':');

    if (colon > at && colon > authority.lastIndexOf(']')) {
        return {authority.left(colon), authority.mid(colon + 1)};
    }

    return {authority, QString()};
}

QString stripHttp(const QString &value)
{
    return value.startsWith("http://", Qt::CaseInsensitive) ? value.mid(7) : value;
}
}

SystemProxy internetSettingsProxy(bool enabled, const QString &server)
{
    if (!enabled) {
        return {};
    }

    if (!server.contains('=')) {
        return splitPort(stripHttp(server.trimmed()));
    }

    for (const QString &entry : server.split(';', Qt::SkipEmptyParts)) {
        const QString e = entry.trimmed();

        if (e.startsWith("http=", Qt::CaseInsensitive)) {
            return splitPort(stripHttp(e.mid(5).trimmed()));
        }
    }

    return {};
}

SystemProxy environmentProxy(const QString &url)
{
    QString rest = url.trimmed();

    if (rest.contains("://")) {
        if (!rest.startsWith("http://", Qt::CaseInsensitive)) {
            return {};
        }

        rest = rest.mid(7);
    }

    // The authority ends at the first '/', '?' or '#' after the login.
    const int from = rest.lastIndexOf('@') + 1;
    const int end = rest.indexOf(QRegularExpression("[/?#]"), from);
    return splitPort(rest.left(end));
}

SystemProxy systemProxy()
{
#ifdef Q_OS_WIN
    QSettings s("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings", QSettings::NativeFormat);
    return internetSettingsProxy(s.value("ProxyEnable").toInt() != 0, s.value("ProxyServer").toString());
#else
    const QString lower = qEnvironmentVariable("http_proxy");
    return environmentProxy(lower.isEmpty() ? qEnvironmentVariable("HTTP_PROXY") : lower);
#endif
}
