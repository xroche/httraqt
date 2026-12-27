// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QTBROWSERLOGIN_FILTERBLOCK_H
#define QTBROWSERLOGIN_FILTERBLOCK_H

class QObject;
class QWidget;

/// Records window TOP and the windows Qt's window modality blocks for LOGIN now. Returns a blocker that LOGIN owns.
/// GUI thread only.
QObject *recordParentBlock(QWidget *top, QWidget *login);

/// Blocks input to the windows BLOCKER recorded, to their tool windows, shortcuts and menu bars, with event filters
/// until LOGIN is destroyed. It never disables them, and skips the deleted ones.
void startParentBlock(QObject *blocker);

#endif
