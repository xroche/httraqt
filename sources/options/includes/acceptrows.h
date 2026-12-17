// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ACCEPTROWS_H
#define ACCEPTROWS_H

#include <QString>
#include <QStringList>

/// Returns the profile key of an Accept row: AcceptDefault for a null KIND,
/// else "Accept" and KIND capitalized (AcceptImage for "image").
QString acceptProfileKey(const char *kind);

/// Returns the values a row offers after "Automatic": the Chrome, Firefox and
/// old httrack presets for KIND without duplicates, then "*/*". KIND is one of
/// hts_accept_kinds(), or null for the Default row, which has no presets.
QStringList acceptChoices(const char *kind);

/// Returns the browsers ("chrome", "firefox", "legacy") whose preset for KIND
/// is exactly VALUE.
QStringList acceptPresetBrowsers(const char *kind, const QString &value);

#endif
