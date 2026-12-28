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


// Joins HOST with LOGIN and PASS, which are already encoded.
static QString joinEncoded(const QString &host, const QString &login, const QString &pass)
{
    const int start = hostStart(host);

    if (login.isEmpty() || host.mid(start).trimmed().isEmpty()) {
        return host;
    }

    return host.left(start) + login + ":" + pass + "@" + host.mid(start);
}


static QString encoded(const QString &field)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(field));
}


QString joinProxy(const ProxyParts &parts)
{
    return joinEncoded(parts.host, encoded(parts.login), encoded(parts.pass));
}


QString editedProxy(const QString &loaded, const ProxyParts &fields)
{
    const ProxyParts was = splitProxy(loaded);
    const int start = hostStart(loaded);
    const int at = loaded.lastIndexOf('@');
    const QString userInfo = at < 0 ? QString() : loaded.mid(start, at - start);
    const int colon = userInfo.indexOf(':');
    const QString rawLogin = colon < 0 ? userInfo : userInfo.left(colon);
    const QString rawPass = colon < 0 ? QString() : userInfo.mid(colon + 1);

    if (fields.login == was.login && fields.pass == was.pass && fields.host == was.host.trimmed()) {
        return loaded;
    }

    // An unedited field keeps its own encoding, which splitProxy() may have left raw.
    return joinEncoded(fields.host, fields.login == was.login ? rawLogin : encoded(fields.login),
                       fields.pass == was.pass ? rawPass : encoded(fields.pass));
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


HostPort splitHostPort(const QString &address)
{
    // A login may hold ':' and '/', so only what follows the last '@' is host and port.
    const int scheme = hostStart(address);
    const int start = scheme + address.mid(scheme).lastIndexOf('@') + 1;
    QString rest = address.mid(start);
    const int path = rest.indexOf('/');

    if (path >= 0) {
        rest.truncate(path); // the engine would read a path as part of the host
    }

    // Text after the colon that is not a number may be a password still being typed, so keep it.
    static const QRegularExpression hostPort("^(\\[[^\\]]*\\]|[^:\\[\\]]+):([^:]*)$");
    const QRegularExpressionMatch m = hostPort.match(rest);

    if (!m.hasMatch()) {
        return {address.left(start) + rest, -1};
    }

    static const QRegularExpression digits("^[0-9]*$");

    if (!digits.match(m.captured(2)).hasMatch()) {
        return {address, -1};
    }

    const int port = m.captured(2).size() <= 5 ? m.captured(2).toInt() : 0;
    return {address.left(start) + m.captured(1), port >= 1 && port <= 65535 ? port : -1};
}


QString withoutTypeScheme(const QString &address, int type)
{
    const QString scheme = proxyScheme(type);
    return !scheme.isEmpty() && address.startsWith(scheme, Qt::CaseInsensitive) ? address.mid(scheme.size()) : address;
}


int defaultProxyPort(const QString &proxy)
{
    // Same rule as the engine's proxy_default_port().
    const QString p = proxy.trimmed();
    return p.startsWith("socks5:", Qt::CaseInsensitive) || p.startsWith("socks5h:", Qt::CaseInsensitive) ? 1080 : 8080;
}
