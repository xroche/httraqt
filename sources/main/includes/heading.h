// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HEADING_H
#define HEADING_H

class QLabel;

/// Makes screen readers read @p label as a heading. Call it before the label is first shown.
void markHeading(QLabel *label);

#endif
