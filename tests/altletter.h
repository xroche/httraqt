// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HTTRAQT_TESTS_ALTLETTER_H
#define HTTRAQT_TESTS_ALTLETTER_H

#include <QString>

// Returns @p text without its Alt letter marker. A literal "&&" stays.
inline QString noAlt(const QString &text)
{
    QString out;

    for (int i = 0; i < text.size(); i++) {
        if (text[i] == '&' && i + 1 < text.size()) {
            i++;
        }

        out += text[i];
    }

    return out;
}

#endif
