// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef RESOURCEDIRS_H
#define RESOURCEDIRS_H

#include <QString>
#include <QStringList>
#include <QUrl>

/// The folders that may hold lang/, searched in this order.
/// @p appDir is the executable's folder, which is Contents/MacOS in a macOS bundle.
QStringList resourceRoots(const QString &appDir);

/// The first "<root>/<sub>/" of @p roots that exists, or an empty string when none does.
QString findResourceDir(const QStringList &roots, const QString &sub);

/// Returns the folders that may hold the engine's help pages, the macOS bundle copy first.
QStringList helpRoots(const QString &appDir);

/// Returns the folders that may hold the engine's language catalogs, the macOS bundle copy first.
QStringList langRoots(const QString &appDir);

/// Returns the URL of help @p page, a file name with an optional "#anchor".
/// It is the first copy found in @p roots, or else the copy on www.httrack.com.
QUrl helpUrl(const QStringList &roots, const QString &page);

#endif
