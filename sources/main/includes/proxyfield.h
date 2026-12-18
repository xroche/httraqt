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

/// Returns LOADED when FIELDS are what splitProxy() gave for it, so that an odd
/// value nobody edited is kept byte for byte. Else returns joinProxy(FIELDS).
QString editedProxy(const QString &loaded, const ProxyParts &fields);

/// Returns the -P prefix of a ProxyType: "", "socks5://" or "connect://".
/// Any other value is plain HTTP, as in the engine.
QString proxyScheme(int type);

#endif
