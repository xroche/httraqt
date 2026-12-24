// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef URLLOGIN_H
#define URLLOGIN_H

#include <QString>

/// Returns @p address with the login and password put in front of its host,
/// escaped as the engine expects, and "http://" added when it has no scheme.
/// An empty @p login returns @p address unchanged.
QString urlWithLogin(const QString &login, const QString &password, const QString &address);

#endif
