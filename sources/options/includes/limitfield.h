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

// Gives the text of an engine default: a whole number in full, else up to 7 significant digits.
QString defaultCueText(double value);

// Shows value in grey while the field is empty, as the value the engine uses then.
void setDefaultCue(QComboBox &box, double value);
void setDefaultCue(QLineEdit &edit, double value);

// Shows an engine default rate in bytes per second, in MB like the field.
void setDefaultRateCue(QComboBox &box, double bytes);

#endif
