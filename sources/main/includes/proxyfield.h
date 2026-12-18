// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef PROXYFIELD_H
#define PROXYFIELD_H

#include <QString>

/// The Proxy profile value cut into the fields of the Proxy page.
struct ProxyParts {
    QString login;
    QString pass;
    QString host; // with the scheme the user typed, if any
};

/// Splits a Proxy value "[scheme://][login[:pass]@]host" as WinHTTrack does:
/// the login ends at the first ':', the host starts after the last '@'.
ProxyParts splitProxy(const QString &proxy);

/// Joins the fields back into a Proxy value. A blank login drops the password,
/// as in WinHTTrack.
QString joinProxy(const ProxyParts &parts);

/// Returns the -P prefix of a ProxyType: "", "socks5://" or "connect://".
/// Any other value is plain HTTP, as in the engine.
QString proxyScheme(int type);

#endif
