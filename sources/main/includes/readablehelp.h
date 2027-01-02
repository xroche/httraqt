// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef READABLEHELP_H
#define READABLEHELP_H

#include <QColor>

/// Returns the WCAG contrast ratio of two opaque colours, from 1 to 21.
double contrastRatio(const QColor &a, const QColor &b);

/// Returns the colour between @p base and @p text that is nearest to @p base and still has 4.5:1 contrast with it.
/// Returns @p text if even @p text has less.
QColor readablePlaceholder(const QColor &text, const QColor &base);

/// Returns @p link if it has 4.5:1 on @p window and @p base, else the first colour toward @p text that has.
QColor readableLink(const QColor &link, const QColor &text, const QColor &window, const QColor &base);

/// Installs an application event filter that keeps tooltips, placeholder text and links readable.
/// A tooltip stays until the pointer leaves, Escape only hides it, and the placeholder and link colours follow each palette change.
void installReadableHelp();

#endif
