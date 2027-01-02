// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#ifndef HTTRAQT_TESTS_DECIMALDOT_H
#define HTTRAQT_TESTS_DECIMALDOT_H

#include <QRegularExpression>
#include <QString>

// Returns @p text with commas between digits made dots, because the engine may print either.
inline QString decimalDot(QString text)
{
    static const QRegularExpression comma(QStringLiteral("(\\d),(\\d)"));
    return text.replace(comma, QStringLiteral("\\1.\\2"));
}

#endif
