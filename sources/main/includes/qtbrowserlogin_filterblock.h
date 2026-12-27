// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QTBROWSERLOGIN_FILTERBLOCK_H
#define QTBROWSERLOGIN_FILTERBLOCK_H

class QWidget;

/// Blocks input to window TOP and to the windows Qt's window modality blocks for LOGIN, their tool windows, shortcuts
/// and menu bars, with event filters until LOGIN is destroyed. It never disables them. GUI thread only.
void blockParentByFilter(QWidget *top, QWidget *login);

#endif
