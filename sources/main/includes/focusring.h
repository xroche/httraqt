// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef FOCUSRING_H
#define FOCUSRING_H

#include <QList>

// On the Fusion style, rings the control that keyboard focus reaches in the window text colour,
// because Fusion's own focus outline is too faint in dark mode (WCAG 2.4.7, 1.4.11).
// Call it once the QApplication exists and its style is set; later calls do nothing.
void installFocusRing();

class QDialogButtonBox;
class QWidget;

// Chains Tab through @p before, then the buttons of @p box as shown, then @p after.
// On Qt 6.4 a button box in the Tab chain sends focus back to its first button.
// The widgets in @p before and @p after must live as long as @p box.
void tabThroughButtons(const QList<QWidget *> &before, QDialogButtonBox *box, const QList<QWidget *> &after);

#endif
