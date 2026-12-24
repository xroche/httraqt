// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef SYSTEMPROXY_H
#define SYSTEMPROXY_H

#include <QString>

/// Holds a proxy the system offers: a Proxy value "[login[:pass]@]host", and its port.
struct SystemProxy {
    QString proxy;
    QString port;

    bool isEmpty() const
    {
        return proxy.isEmpty();
    }
};

/// Returns the HTTP proxy of Windows' Internet Settings, or an empty one when @p enabled is false.
/// @p server is ProxyServer: "host:port" for every protocol, or entries such as "http=h:80;https=h:443".
SystemProxy internetSettingsProxy(bool enabled, const QString &server);

/// Returns the proxy of an http_proxy value "[http://][login[:pass]@]host[:port][/]".
/// Another scheme gives an empty proxy, because the Proxy page sets the protocol apart.
SystemProxy environmentProxy(const QString &url);

/// Returns the system's HTTP proxy: Internet Settings on Windows, http_proxy elsewhere.
SystemProxy systemProxy();

#endif
