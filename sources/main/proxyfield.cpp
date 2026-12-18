// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QRegularExpression>
#include <QUrl>
#include "includes/proxyfield.h"

// Returns where the part after "scheme://" starts, or 0.
static int hostStart(const QString &proxy)
{
    static const QRegularExpression scheme("^[A-Za-z][A-Za-z0-9+.-]*://");
    const QRegularExpressionMatch m = scheme.match(proxy);
    return m.hasMatch() ? m.capturedLength() : 0;
}


ProxyParts splitProxy(const QString &proxy)
{
    const int start = hostStart(proxy);
    const int at = proxy.lastIndexOf('@');

    if (at < 0) {
        return {QString(), QString(), proxy};
    }

    const QString userInfo = proxy.mid(start, at - start);
    const int colon = userInfo.indexOf(':');
    const QString host = proxy.left(start) + proxy.mid(at + 1);
    const auto decoded = [](const QString &s) {
        return QUrl::fromPercentEncoding(s.toUtf8());
    };

    if (colon < 0) {
        return {decoded(userInfo), QString(), host};
    }

    return {decoded(userInfo.left(colon)), decoded(userInfo.mid(colon + 1)), host};
}


QString joinProxy(const ProxyParts &parts)
{
    const int start = hostStart(parts.host);

    if (parts.login.isEmpty() || parts.host.mid(start).trimmed().isEmpty()) {
        return parts.host;
    }

    const QByteArray userInfo = QUrl::toPercentEncoding(parts.login) + ":" + QUrl::toPercentEncoding(parts.pass);
    return parts.host.left(start) + QString::fromLatin1(userInfo) + "@" + parts.host.mid(start);
}


QString proxyScheme(int type)
{
    switch (type) {
        case 1:
            return "socks5://";

        case 2:
            return "connect://";

        default:
            return QString();
    }
}
