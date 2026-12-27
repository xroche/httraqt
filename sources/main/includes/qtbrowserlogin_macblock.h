// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QTBROWSERLOGIN_MACBLOCK_H
#define QTBROWSERLOGIN_MACBLOCK_H

class QWidget;

/// Blocks input to window TOP, its tool windows, its shortcuts and its menu bar until LOGIN is destroyed.
/// It never disables TOP. macOS uses it because a window-modal window becomes a sheet there. GUI thread only.
void blockParentByFilter(QWidget *top, QWidget *login);

#endif
