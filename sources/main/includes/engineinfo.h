// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ENGINEINFO_H
#define ENGINEINFO_H

#include <QString>
#include <QUrl>

struct httrackp;

/// Returns the engine version for About, with its build features in parentheses when any.
QString engineVersionText(const char *version, const char *features);

/// Returns the engine's update-check URL for the catalog basename @p language, such as "English".
QUrl updateUrl(const QString &language);

/// Returns the engine's default options. It is shared and never freed.
const httrackp *engineDefaults();

/// Starts the network the engine needs, which is Winsock on Windows, once per process. Returns false when it cannot start.
bool startEngineNetwork();

#endif
