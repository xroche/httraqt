// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef USERSETTINGS_H
#define USERSETTINGS_H

#include <QSettings>

/// These name the per-user settings store.
inline constexpr char settingsOrganization[] = "HTTrack";
inline constexpr char settingsApplication[] = "HTTraQt";

/// Returns the per-user settings store, or a separate one in QStandardPaths test mode.
QSettings userSettings();

/// Returns a new install's base folder: ~/websites on Linux, as in WebHTTrack, or Documents/My Web Sites on macOS.
QString defaultWorkDir();

/// Returns the path= of @p home/.httrack.ini, else @p home/websites, if that folder holds a project. Else returns empty.
/// An unreadable file or a relative path counts as no path=.
QString webHttrackWorkDir(const QString &home);

/// Returns the base folder to use when none is saved. On macOS it is WebHTTrack's if that holds a project, else defaultWorkDir().
QString firstWorkDir();

/// Copies all keys of @p from, which may be null, into @p to, once only. A marker key in @p to records this.
/// It never writes to @p from, and it turns off the fallbacks of both. Returns true when keys were copied and saved.
bool copySettings(QSettings *from, QSettings &to);

/// Imports the settings that versions up to 1.4.11 stored under "KarboSoft", on the first run only.
/// Call it before the first settings read. It never writes the old store, so an older version still finds it.
void importLegacySettings();

#endif
