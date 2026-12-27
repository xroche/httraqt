// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QTBROWSERLOGIN_FILTERBLOCK_H
#define QTBROWSERLOGIN_FILTERBLOCK_H

class QWidget;

/// Blocks input to window TOP, its tool windows, its shortcuts and its menu bar with event filters until LOGIN is
/// destroyed. It never disables TOP. GUI thread only.
void blockParentByFilter(QWidget *top, QWidget *login);

#endif
