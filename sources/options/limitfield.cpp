// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QComboBox>
#include <QLineEdit>
#include <QLocale>

#include "includes/limitfield.h"

// The shortest text that reads back as the same double, so the saved bytes do not change.
static QString limitText(double mb)
{
    return mb == -1.0 ? QString() : QString::number(mb, 'g', QLocale::FloatingPointShortest);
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
    bool ok;
    const double mb = text.toDouble(&ok);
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
