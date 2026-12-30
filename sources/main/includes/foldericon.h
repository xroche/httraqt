// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef FOLDERICON_H
#define FOLDERICON_H

#include <QString>

/// Creates the base folder @p dir and its parents, and returns false on failure.
/// A folder this call created gets the HTTraQt icon, and a failure there is silent.
/// An existing folder is never changed.
bool makeBaseFolder(const QString &dir);

#ifdef Q_OS_MACOS
/// Gives the folder @p dir the icon in the .icns file @p icns. Does nothing when @p icns cannot be read.
void setMacFolderIcon(const QString &dir, const QString &icns);
#endif

#endif
