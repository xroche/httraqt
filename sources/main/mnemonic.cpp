// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/mnemonic.h"

#include <QAbstractButton>
#include <QHash>
#include <QSet>
#include <QGroupBox>
#include <QLabel>
#include <QWidget>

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

// Can @p c be an Alt letter? Han and Kana have no case, and no keyboard types them with Alt.
static bool isCased(QChar c)
{
    return c.toLower() != c.toUpper();
}

// Gives @p texts[i] a letter, moving the texts that hold its letters to other free ones if needed.
// @p owner maps a lower-case letter to the text that holds it, or to -1 for a catalog letter that stays.
static bool place(int i, const QStringList &texts, QList<int> &at, QHash<QChar, int> &owner, QSet<QChar> &seen)
{
    for (int k = 0; k < texts[i].size(); k++) {
        const QChar c = texts[i][k].toLower();

        if (!isCased(c) || seen.contains(c)) {
            continue;
        }

        seen.insert(c);
        const int holder = owner.value(c, -2);

        if (holder == -2 || (holder >= 0 && place(holder, texts, at, owner, seen))) {
            at[i] = k;
            owner[c] = i;
            return true;
        }
    }

    return false;
}

QStringList withMnemonics(const QList<QPair<QString, QChar> > &items)
{
    QStringList texts;
    QList<int> at; // where each text's new letter goes, or -1
    QHash<QChar, int> owner;

    // The catalog's own letters are reserved first, so no earlier text takes them.
    for (const QPair<QString, QChar> &item : items) {
        const int given = givenMnemonic(item.first);

        if (given >= 0) {
            owner[item.first[given].toLower()] = -1;
        }

        texts << item.first;
        at << -1;
    }

    // Each text takes its preferred letter, else its first free one.
    for (int i = 0; i < texts.size(); i++) {
        const QChar want = items[i].second.toLower();

        for (int k = 0; k < texts[i].size() && at[i] < 0 && givenMnemonic(texts[i]) < 0; k++) {
            if (isCased(texts[i][k]) && texts[i][k].toLower() == want && !owner.contains(want)) {
                at[i] = k;
            }
        }

        for (int k = 0; k < texts[i].size() && at[i] < 0 && givenMnemonic(texts[i]) < 0; k++) {
            if (isCased(texts[i][k]) && !owner.contains(texts[i][k].toLower())) {
                at[i] = k;
            }
        }

        if (at[i] >= 0) {
            owner[texts[i][at[i]].toLower()] = i;
        }
    }

    // A text left without one may take a letter from a text that can move to another.
    for (int i = 0; i < texts.size(); i++) {
        if (at[i] < 0 && givenMnemonic(texts[i]) < 0) {
            QSet<QChar> seen;
            place(i, texts, at, owner, seen);
        }
    }

    for (int i = 0; i < texts.size(); i++) {
        if (at[i] >= 0) {
            texts[i].insert(at[i], '&');
        }
    }

    return texts;
}


// The text the widget had before giveMnemonics() added its '&', and the text it set.
static const char *const baseText = "_mnemonicBase";
static const char *const givenText = "_mnemonicGiven";

// Returns @p w's text, or a null string when it takes no Alt letter.
static QString mnemonicText(const QWidget *w)
{
    if (const QAbstractButton *b = qobject_cast<const QAbstractButton *>(w)) {
        return b->text();
    }

    if (const QGroupBox *g = qobject_cast<const QGroupBox *>(w)) {
        return g->isCheckable() ? g->title() : QString();
    }

    if (const QLabel *l = qobject_cast<const QLabel *>(w)) {
        return l->buddy() != nullptr ? l->text() : QString();
    }

    return QString();
}

static void setMnemonicText(QWidget *w, const QString &text)
{
    if (QAbstractButton *b = qobject_cast<QAbstractButton *>(w)) {
        b->setText(text);
    } else if (QGroupBox *g = qobject_cast<QGroupBox *>(w)) {
        g->setTitle(text);
    } else if (QLabel *l = qobject_cast<QLabel *>(w)) {
        l->setText(text);
    }
}

void giveMnemonics(const QList<QWidget *> &scopes, const QStringList &taken)
{
    QList<QWidget *> widgets;

    for (QWidget *scope : scopes) {
        for (QWidget *w : QList<QWidget *> {scope} + scope->findChildren<QWidget *>()) {
            if (!widgets.contains(w) && !mnemonicText(w).isEmpty()) {
                widgets << w;
            }
        }
    }

    QList<QPair<QString, QChar> > items;

    for (const QString &t : taken) {
        items << qMakePair(t, QChar());
    }

    for (QWidget *w : widgets) {
        const QString text = mnemonicText(w);
        // A text this function lettered goes back to its own, so a second call does not add a second '&'.
        items << qMakePair(text == w->property(givenText).toString() ? w->property(baseText).toString() : text, QChar());
    }

    const QStringList texts = withMnemonics(items);

    for (int i = 0; i < widgets.size(); i++) {
        const QString &text = texts[taken.size() + i];
        widgets[i]->setProperty(baseText, items[taken.size() + i].first);
        widgets[i]->setProperty(givenText, text);
        setMnemonicText(widgets[i], text);
    }
}
