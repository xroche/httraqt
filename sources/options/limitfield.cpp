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
    return c == '.' || QLocale().decimalPoint() == c;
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

void insertInCombo(QComboBox &box, const QString &s)
{
    bool ok;
    const double value = s.toDouble(&ok);

    if (!ok) {
        return;
    }

    int ib = qMin(1, box.count()); // the first item is the empty one

    for (; ib < box.count(); ++ib) {
        const double item = box.itemText(ib).toDouble(&ok);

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

QString defaultCueText(double value)
{
    // %g writes a whole number past seven digits in exponent form.
    if (value == std::trunc(value)) {
        return QString::number(value, 'f', 0);
    }

    return QString::number(value, 'g', 7);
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
