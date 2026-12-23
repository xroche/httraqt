// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef FITSCREEN_H
#define FITSCREEN_H

#include <QSize>

class QScrollArea;
class QWidget;

/// Moves @p content into a new frameless scroll area that takes its place in its parent layout or splitter.
/// The window can then be smaller than @p content needs. Returns the scroll area, which the old parent owns.
QScrollArea *wrapInScrollArea(QWidget *content);

/// Gives @p area the room its content needs, unless the window would then not fit in @p avail.
/// Then grows the window up to @p avail to fit both. Call it again when the content changes.
void fitScrollArea(QScrollArea *area, const QSize &avail);

/// Calls fitScrollArea() with the available size of the window's screen, once the window is shown.
void fitScrollArea(QScrollArea *area);

/// Grows the window @p top to show all its text, widening it when wrapped text would be taller than the screen.
void fitWindow(QWidget *top);

/// Same as fitWindow(), for a screen whose available size is @p avail.
void fitWindow(QWidget *top, const QSize &avail);

#endif
