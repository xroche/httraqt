// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/mnemonic.h"

QStringList withMnemonics(const QList<QPair<QString, QChar> > &items)
{
    QString used; // lower-case letters already taken in this menu
    QStringList texts;

    for (const QPair<QString, QChar> &item : items) {
        QString text = item.first;
        int at = -1;
        const int given = text.indexOf('&');

        if (given >= 0) {
            if (given + 1 < text.size()) {
                used += text[given + 1].toLower();
            }

            texts << text;
            continue;
        }

        if (!item.second.isNull()) {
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
