// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef FITSCREEN_H
#define FITSCREEN_H

#include <QSize>

class QScrollArea;
class QWidget;

/// Moves @p content into a new scroll area in its place, so the window can be smaller, and returns the area.
QScrollArea *wrapInScrollArea(QWidget *content);

/// Once the window is shown, grows @p area and its window to fit the content, within the screen.
void fitScrollArea(QScrollArea *area);

/// Once @p top is shown, grows it to show all its text, within the screen.
void fitWindow(QWidget *top);

#endif
