// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HEADING_H
#define HEADING_H

class QLabel;
class QString;

/// setTitledText() shows the first paragraph of @p text in @p title, which screen readers read as a heading, and the rest in @p body.
/// A text with no blank line goes whole to @p body, and @p title is hidden.
void setTitledText(QLabel *title, QLabel *body, const QString &text);

#endif
