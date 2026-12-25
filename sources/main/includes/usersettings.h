// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef USERSETTINGS_H
#define USERSETTINGS_H

#include <QSettings>

/// The organization and application names of the per-user settings store.
inline constexpr char settingsOrganization[] = "HTTrack";
inline constexpr char settingsApplication[] = "HTTraQt";

/// Returns the per-user settings store.
QSettings userSettings();

/// Copies every key of @p from into @p to when @p to has no key of its own, then syncs @p to.
/// It never writes to @p from. Returns true when keys were copied and saved.
bool copySettings(QSettings &from, QSettings &to);

/// Imports the settings that versions up to 1.4.11 stored under "KarboSoft", once.
/// Call it before the first settings read. The old store is left as is, so an older version still finds it.
void importLegacySettings();

#endif
