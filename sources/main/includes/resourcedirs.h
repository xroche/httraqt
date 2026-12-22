// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef RESOURCEDIRS_H
#define RESOURCEDIRS_H

#include <QString>
#include <QStringList>
#include <QUrl>

/// Returns the folders that may hold the engine's help pages, the macOS bundle copy first.
QStringList helpRoots(const QString &appDir);

/// Returns the folders that may hold the engine's language catalogs, the macOS bundle copy first.
QStringList langRoots(const QString &appDir);

/// Returns the URL of help @p page, a file name with an optional "#anchor".
/// It is the first copy found in @p roots, or else the copy on www.httrack.com.
QUrl helpUrl(const QStringList &roots, const QString &page);

/// Returns the URL of section @p topic of the guide, in its Windows variant like the program's pages.
QUrl guideUrl(const QStringList &roots, const QString &topic);

/// Returns the guide section of wizard page @p page, from 0 (start) to 5 (done), or nullptr.
const char *wizardHelpTopic(int page);

#endif
