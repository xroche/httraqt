// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef FOLDERICON_H
#define FOLDERICON_H

#include <QString>

/// Creates the base folder @p dir with its parents, and returns false when it does not exist afterwards.
/// A folder this call created gets the HTTraQt icon in the file manager, on a best-effort basis that reports nothing.
/// A folder that already existed is never changed.
bool makeBaseFolder(const QString &dir);

#endif
