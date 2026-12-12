// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef WINI_HEADER
#define WINI_HEADER

#include <QSettings>

// QSettings format for WinHTTrack's winprofile.ini: plain key=value lines, newlines as %0d%0a.
bool readWIniFile(QIODevice &device, QSettings::SettingsMap &map);
bool writeWIniFile(QIODevice &device, const QSettings::SettingsMap &map);

#endif
