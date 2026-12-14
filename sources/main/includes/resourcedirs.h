// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef RESOURCEDIRS_H
#define RESOURCEDIRS_H

#include <QString>
#include <QStringList>

/// The folders that may hold lang/ and help/, searched in this order.
/// @p appDir is the folder of the executable; inside a macOS bundle it is Contents/MacOS.
QStringList resourceRoots(const QString &appDir);

/// The first "<root>/<sub>/" of @p roots that exists, or an empty string when none does.
QString findResourceDir(const QStringList &roots, const QString &sub);

#endif
