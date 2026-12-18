// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/proxyfield.h"

static int hostStart(const QString &proxy)
{
    const int scheme = proxy.indexOf("://");
    return scheme >= 0 ? scheme + 3 : 0;
}


ProxyParts splitProxy(const QString &proxy)
{
    const int start = hostStart(proxy);
    const int at = proxy.lastIndexOf('@');

    if (at < start) {
        return {QString(), QString(), proxy};
    }

    const QString userInfo = proxy.mid(start, at - start);
    const int colon = userInfo.indexOf(':');
    const QString host = proxy.left(start) + proxy.mid(at + 1);

    if (colon < 0) {
        return {userInfo, QString(), host};
    }

    return {userInfo.left(colon), userInfo.mid(colon + 1), host};
}


QString joinProxy(const ProxyParts &parts)
{
    if (parts.login.isEmpty()) {
        return parts.host;
    }

    const int start = hostStart(parts.host);
    return parts.host.left(start) + parts.login + ":" + parts.pass + "@" + parts.host.mid(start);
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
