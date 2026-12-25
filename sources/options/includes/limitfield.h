// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LIMITFIELD_HEADER
#define LIMITFIELD_HEADER

#include <QString>

class QComboBox;
class QLineEdit;
struct httrackp;

namespace Ui
{
class limitsForm;
class flowForm;
}

// Shows a limit in MB in the field, or leaves it empty when the limit is -1.
void setLimit(QComboBox &box, double mb);
void setLimit(QLineEdit &edit, double mb);

// Reads a limit in MB from a field's text, with "," or "." as decimal point, or gives -1 when the text is empty or not a number.
double readLimit(const QString &text);

// Selects s in a combo sorted by value after its empty first item, and inserts s in order when missing.
void insertInCombo(QComboBox &box, const QString &s);

// Gives the text of an engine default: a whole number in full, else up to 7 significant digits.
QString defaultCueText(double value);

// Shows the engine defaults in grey in the empty number fields of the Limits page.
void setLimitsCues(Ui::limitsForm &form, const httrackp &defaults);

// Shows them on the Flow Control page.
void setFlowCues(Ui::flowForm &form, const httrackp &defaults);

#endif
