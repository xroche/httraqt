// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HTTRAQT_TESTS_ALTLETTER_H
#define HTTRAQT_TESTS_ALTLETTER_H

#include <QString>

// Returns @p text as shown: no Alt marker, and "&&" as "&".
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

// Returns where @p text's Alt letter is, or -1, and counts the letters in @p count.
inline int letterAt(const QString &text, int &count)
{
    int at = -1;
    count = 0;

    for (int i = 0; i + 1 < text.size(); i++) {
        if (text[i] == '&') {
            if (text[i + 1] != '&') {
                at = i + 1;
                count++;
            }

            i++;
        }
    }

    return at;
}

#endif
