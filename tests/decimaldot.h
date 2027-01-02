// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HTTRAQT_TESTS_DECIMALDOT_H
#define HTTRAQT_TESTS_DECIMALDOT_H

#include <QRegularExpression>
#include <QString>

// Returns @p text with a decimal comma between digits made a dot, so a size check passes with an engine that prints either.
inline QString decimalDot(QString text)
{
    static const QRegularExpression comma(QStringLiteral("(\\d),(\\d)"));
    return text.replace(comma, QStringLiteral("\\1.\\2"));
}

#endif
