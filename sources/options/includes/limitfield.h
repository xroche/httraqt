// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LIMITFIELD_HEADER
#define LIMITFIELD_HEADER

#include <initializer_list>
#include <QString>

class QComboBox;
class QLineEdit;
class QWidget;
struct httrackp;

namespace Ui
{
class limitsForm;
class flowForm;
}

// Shows a limit in MB in the field, or leaves it empty when the limit is -1.
void setLimit(QComboBox &box, double mb);
void setLimit(QLineEdit &edit, double mb);

// Is text digits with at most one decimal sign, "." or the user locale's decimal point, and no group separator?
bool limitTextAllowed(const QString &text);

// Lets the field take only what limitTextAllowed() allows. The validator is owned by edit.
void setLimitValidator(QLineEdit &edit);

// Reads a limit in MB from text that limitTextAllowed() allows, or gives -1.
double readLimit(const QString &text);

// Selects s in a combo sorted by value after its empty first item, and inserts s in order when missing.
void insertInCombo(QComboBox &box, const QString &s);

enum class NumberKind { Whole, Decimal };

// Selects the typed value of box in its list when it is a number in [min, max]. A refused value stays shown, out of the list.
void acceptComboValue(QComboBox &box, double min, double max, NumberKind kind);

struct ComboRange {
    QComboBox *box;
    double min;
    double max;
    NumberKind kind;
};

// Connects each box so acceptComboValue() runs when its typing ends, by Return or a focus change.
void checkWhenTyped(std::initializer_list<ComboRange> ranges);

// Returns the first enabled box of @p page given to checkWhenTyped() whose typed text is not a number in its range, or nullptr.
// Sets @p min and @p max to that box's range.
QComboBox *outOfRange(const QWidget &page, double &min, double &max);

// Gives the text of an engine default: a whole number in full, else up to 3 significant digits.
QString defaultCueText(double value);

// Shows the engine defaults in grey in the empty number fields of the Limits page.
void setLimitsCues(Ui::limitsForm &form, const httrackp &defaults);

// Shows them on the Flow Control page.
void setFlowCues(Ui::flowForm &form, const httrackp &defaults);

#endif
