// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef SMOKEHOOK_H
#define SMOKEHOOK_H

#include <QString>

class HTTraQt;

/// Test hook: mirrors the project folder @p dir in @p window, unattended, and prints "httraqt: smoke mirror <end>".
/// Exits 0 for a complete mirror, else 1, also on a modal box, a page stuck for 30 s or 5 minutes.
/// Call it before the first modal box can open.
void startSmokeMirror(HTTraQt *window, const QString &dir);

/// Prints "httraqt: smoke mirror failed: @p why" and exits 1, for a failure before startSmokeMirror().
[[noreturn]] void failSmokeMirror(const QString &why);

#endif
