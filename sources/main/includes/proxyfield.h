// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef PROXYFIELD_H
#define PROXYFIELD_H

#include <QString>

/// Holds the fields of the Proxy page. Login and password are plain text.
struct ProxyParts {
    QString login;
    QString pass;
    QString host; // keeps a typed scheme://
};

/// Splits a Proxy value "[scheme://][login[:pass]@]host" and decodes %XX in the
/// login and password. The login ends at the first ':' and the host starts
/// after the last '@'.
ProxyParts splitProxy(const QString &proxy);

/// Joins the fields into a Proxy value, %-encoding the login and password
/// because the engine decodes them. A blank login or host drops both.
QString joinProxy(const ProxyParts &parts);

/// Returns LOADED with the FIELDS the user changed from splitProxy(LOADED).
/// Unchanged fields keep their bytes, so an odd value keeps its meaning.
QString editedProxy(const QString &loaded, const ProxyParts &fields);

/// Returns the -P prefix of a ProxyType: "", "socks5://" or "connect://".
/// Any other value is plain HTTP, as in the engine.
QString proxyScheme(int type);

/// Holds an address split by splitHostPort().
struct HostPort {
    QString host;
    int port; // 1..65535, or -1 when the address has no port
};

/// Splits a trailing ":PORT" and any "/path" off a typed proxy ADDRESS, as WinHTTrack's address field does.
/// A number outside 1..65535 is dropped with port -1. Text that is not a number stays, with port -1.
/// A bare IPv6 address keeps its colons.
HostPort splitHostPort(const QString &address);

/// Returns ADDRESS without the scheme that ProxyType TYPE already adds to -P.
QString withoutTypeScheme(const QString &address, int type);

/// Returns the port the engine uses for PROXY when no port is set: 1080 for SOCKS5, else 8080.
int defaultProxyPort(const QString &proxy);

#endif
