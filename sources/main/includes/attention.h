// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ATTENTION_H
#define ATTENTION_H

class QDialog;
class QWidget;

/// Flashes @p window for @p msec, or until it is activated when 0. Tests replace it.
extern void (*attentionAlert)(QWidget *window, int msec);

/// Flashes @p window until the user activates it, then runs @p dialog modally and returns what exec() returns.
int execWithAttention(QDialog &dialog, QWidget *window);

#endif
