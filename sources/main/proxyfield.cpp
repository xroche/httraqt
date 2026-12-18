// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cctype>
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


// Decodes the %XX the engine decodes, or returns TEXT unchanged if that is not UTF-8.
static QString decoded(const QString &text)
{
    const QByteArray in = text.toUtf8();
    QByteArray out;

    for (int i = 0; i < in.size(); i++) {
        if (in[i] == '%' && i + 2 < in.size() && isxdigit(uchar(in[i + 1])) && isxdigit(uchar(in[i + 2]))) {
            out += char(in.mid(i + 1, 2).toInt(nullptr, 16));
            i += 2;
        } else {
            out += in[i];
        }
    }

    const QString s = QString::fromUtf8(out);
    return s.toUtf8() == out ? s : text;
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

    // A leading '-' would read as an option on 3.52.0.
    const QByteArray userInfo = QUrl::toPercentEncoding(parts.login, QByteArray(), "-") + ":" + QUrl::toPercentEncoding(parts.pass);
    return parts.host.left(start) + QString::fromLatin1(userInfo) + "@" + parts.host.mid(start);
}


QString editedProxy(const QString &loaded, const ProxyParts &fields)
{
    const ProxyParts was = splitProxy(loaded);

    if (fields.login == was.login && fields.pass == was.pass && fields.host == was.host.trimmed()) {
        return loaded;
    }

    return joinProxy(fields);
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
