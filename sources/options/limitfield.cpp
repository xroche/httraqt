// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cmath>
#include <QComboBox>
#include <QLineEdit>
#include <QLocale>
#include <QValidator>

#include <htsglobal.h>
#include <htsopt.h>

#include "includes/limitfield.h"
#include "ui_OptionsFlow.h"
#include "ui_OptionsLimits.h"

// The shortest text that reads back as the same double, with no exponent, so the saved bytes do not change.
static QString limitText(double mb)
{
    return mb == -1.0 ? QString() : QString::number(mb, 'f', QLocale::FloatingPointShortest);
}

static bool isDecimalSign(QChar c)
{
    // The system's sign too, as the GUI language may differ.
    return c == '.' || QLocale().decimalPoint() == c || QLocale::system().decimalPoint() == c;
}

bool limitTextAllowed(const QString &text)
{
    int signs = 0;

    for (QChar c : text) {
        if (isDecimalSign(c)) {
            signs++;
        } else if (c < '0' || c > '9') {
            return false;
        }
    }

    return signs <= 1;
}

namespace
{
class LimitValidator : public QValidator
{
public:
    explicit LimitValidator(QObject *parent) : QValidator(parent) {}

    State validate(QString &input, int &) const override
    {
        return limitTextAllowed(input) ? Acceptable : Invalid;
    }
};
}

void setLimitValidator(QLineEdit &edit)
{
    edit.setValidator(new LimitValidator(&edit));
}

void setLimit(QComboBox &box, double mb)
{
    if (mb == -1.0) {
        box.setCurrentIndex(box.findText(""));
    } else {
        insertInCombo(box, limitText(mb));
    }
}

void setLimit(QLineEdit &edit, double mb)
{
    edit.setText(limitText(mb));
}

double readLimit(const QString &text)
{
    if (!limitTextAllowed(text)) {
        return -1.0;
    }

    QString c = text;

    for (QChar &ch : c) {
        if (isDecimalSign(ch)) {
            ch = '.';
        }
    }

    bool ok;
    const double mb = QLocale::c().toDouble(c, &ok);

    return ok ? mb : -1.0;
}

// Is s a C number, or a typed limit with the locale's decimal sign such as "0,5"?
static bool comboNumber(const QString &s, double &value)
{
    bool ok;
    value = s.toDouble(&ok);

    if (!ok) {
        value = readLimit(s);
        ok = value != -1.0;
    }

    return ok;
}

void insertInCombo(QComboBox &box, const QString &s)
{
    double value;

    if (!comboNumber(s, value)) {
        return;
    }

    int ib = qMin(1, box.count()); // the first item is the empty one

    for (; ib < box.count(); ++ib) {
        double item;
        const bool ok = comboNumber(box.itemText(ib), item);

        if (ok && item == value) {
            box.setCurrentIndex(ib);
            return;
        }

        if (ok && item > value) {
            break;
        }
    }

    box.insertItem(ib, s);
    box.setCurrentIndex(ib);
}

// Is @p text a number of @p kind in [min, max]?
static bool inRange(const QString &text, double min, double max, NumberKind kind)
{
    bool ok;
    double value;

    if (kind == NumberKind::Decimal) {
        value = readLimit(text);
        ok = value != -1.0;
    } else {
        value = text.toInt(&ok);
    }

    return ok && value >= min && value <= max;
}

void acceptComboValue(QComboBox &box, double min, double max, NumberKind kind)
{
    const QString t = box.lineEdit()->text();

    if (t.isEmpty()) {
        box.setCurrentIndex(0); // the empty item
    } else if (inRange(t, min, max, kind)) {
        insertInCombo(box, t);
    }
}

static const char rangeMin[] = "_rangeMin";
static const char rangeMax[] = "_rangeMax";
static const char rangeDecimal[] = "_rangeDecimal";
static const char rangeTyped[] = "_rangeTyped";

QComboBox *outOfRange(const QWidget &page, double &min, double &max)
{
    for (QComboBox *box : page.findChildren<QComboBox *>()) {
        const QString t = box->currentText();

        // A loaded value passes, as the engine may take it, and so does a box the user cannot change.
        if (box->property(rangeTyped).toBool() && box->isEnabled() && !t.isEmpty()) {
            min = box->property(rangeMin).toDouble();
            max = box->property(rangeMax).toDouble();

            if (!inRange(t, min, max, box->property(rangeDecimal).toBool() ? NumberKind::Decimal : NumberKind::Whole)) {
                return box;
            }
        }
    }

    return nullptr;
}

void checkWhenTyped(std::initializer_list<ComboRange> ranges)
{
    for (const ComboRange &r : ranges) {
        r.box->setInsertPolicy(QComboBox::NoInsert); // acceptComboValue() inserts in numeric order
        r.box->setProperty(rangeMin, r.min);
        r.box->setProperty(rangeMax, r.max);
        r.box->setProperty(rangeDecimal, r.kind == NumberKind::Decimal);
        QObject::connect(r.box->lineEdit(), &QLineEdit::textEdited, r.box, [r] {
            r.box->setProperty(rangeTyped, true);
        });
        QObject::connect(r.box->lineEdit(), &QLineEdit::editingFinished, r.box, [r] {
            acceptComboValue(*r.box, r.min, r.max, r.kind);
        });
    }
}

QString defaultCueText(double value)
{
    // %g writes a whole number past seven digits in exponent form.
    if (value == std::trunc(value)) {
        return QString::number(value, 'f', 0);
    }

    // A grey hint needs no more, and 100000 B/s would otherwise read "0.09536743" MB/s.
    return QString::number(value, 'g', 3);
}

static void setCue(QLineEdit &edit, double value)
{
    edit.setPlaceholderText(defaultCueText(value));
}

static void setCue(QComboBox &box, double value)
{
    setCue(*box.lineEdit(), value);
}

void setLimitsCues(Ui::limitsForm &form, const httrackp &defaults)
{
    setCue(*form.comboMaxDep, defaults.depth);
    setCue(*form.comboMaxExtDep, defaults.extdepth);
    setCue(*form.comboMaxTransf, defaults.maxrate / 1048576.0); // the field is in MB/s
    setCue(*form.comboMaxConn, defaults.maxconn);
    setCue(*form.comboMaxLinks, defaults.maxlink);
}

void setFlowCues(Ui::flowForm &form, const httrackp &defaults)
{
    setCue(*form.labelConn, defaults.maxsoc);
    setCue(*form.labelTimeout, defaults.timeout);
    setCue(*form.labelRetries, defaults.retry);
    setCue(*form.editMaxRetryAfter, defaults.max_retry_after);
}
