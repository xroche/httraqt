// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef FOCUSRING_H
#define FOCUSRING_H

// On the Fusion style, rings the control that keyboard focus reaches in the window text colour,
// because Fusion's own focus outline is too faint in dark mode (WCAG 2.4.7, 1.4.11).
// Call it once the QApplication exists and its style is set; later calls do nothing.
void installFocusRing();

#endif
