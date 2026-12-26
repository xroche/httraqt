// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/mnemonic.h"

// Returns where @p text's Alt letter is, or -1. "&&" is a literal '&', not a marker.
static int givenMnemonic(const QString &text)
{
    for (int i = 0; i + 1 < text.size(); i++) {
        if (text[i] == '&') {
            if (text[i + 1] != '&') {
                return i + 1;
            }

            i++;
        }
    }

    return -1;
}

QStringList withMnemonics(const QList<QPair<QString, QChar> > &items)
{
    QString used; // lower-case letters already taken in this menu

    // The catalog's own letters are reserved first, so no earlier text takes them.
    for (const QPair<QString, QChar> &item : items) {
        const int given = givenMnemonic(item.first);

        if (given >= 0) {
            used += item.first[given].toLower();
        }
    }

    QStringList texts;

    for (const QPair<QString, QChar> &item : items) {
        QString text = item.first;
        int at = -1;

        if (givenMnemonic(text) < 0 && !item.second.isNull()) {
            const QChar want = item.second.toLower();

            for (int i = 0; i < text.size() && at < 0; i++) {
                if (text[i].isLetter() && text[i].toLower() == want && !used.contains(want)) {
                    at = i;
                }
            }

            for (int i = 0; i < text.size() && at < 0; i++) {
                if (text[i].isLetter() && !used.contains(text[i].toLower())) {
                    at = i;
                }
            }
        }

        if (at >= 0) {
            used += text[at].toLower();
            text.insert(at, '&');
        }

        texts << text;
    }

    return texts;
}
