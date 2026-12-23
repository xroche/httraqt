// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef FITSCREEN_H
#define FITSCREEN_H

#include <QSize>

class QScrollArea;
class QWidget;

/// Moves @p content into a new scroll area in its place, so the window can be smaller, and returns the area.
QScrollArea *wrapInScrollArea(QWidget *content);

/// Grows @p area and its window to fit the content, but keeps the window within @p avail.
void fitScrollArea(QScrollArea *area, const QSize &avail);

/// Calls fitScrollArea() for the window's screen once the window is shown, and keeps the window on it.
void fitScrollArea(QScrollArea *area);

/// Calls fitWindow() for the screen of @p top once it is shown, and keeps it on that screen.
void fitWindow(QWidget *top);

/// Grows @p top to show all its text within @p avail, widening it when wrapped text would be too tall.
void fitWindow(QWidget *top, const QSize &avail);

#endif
