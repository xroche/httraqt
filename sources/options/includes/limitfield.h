// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LIMITFIELD_HEADER
#define LIMITFIELD_HEADER

#include <QString>

class QComboBox;
class QLineEdit;

// Shows a limit in MB in the field, or leaves it empty when the limit is -1.
void setLimit(QComboBox &box, double mb);
void setLimit(QLineEdit &edit, double mb);

// Reads a limit in MB from a field's text, or gives -1 when the text is empty or not a number.
double readLimit(const QString &text);

// Selects s in a combo sorted by value after its empty first item, and inserts s in order when missing.
void insertInCombo(QComboBox &box, const QString &s);

#endif
