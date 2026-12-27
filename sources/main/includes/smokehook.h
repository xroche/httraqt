// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef SMOKEHOOK_H
#define SMOKEHOOK_H

#include <QString>

class HTTraQt;

/// Release smoke test hook: runs the mirror of the existing project folder @p dir in @p window, with no person.
/// It prints "httraqt: smoke mirror <end>" on stderr and exits 0 only for a complete mirror.
/// A modal box or no end within 5 minutes exits 1 at once. Call it before the first modal box can open.
void startSmokeMirror(HTTraQt *window, const QString &dir);

#endif
