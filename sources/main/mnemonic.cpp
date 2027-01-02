// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/mnemonic.h"
#include "includes/translator.h"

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

// Returns @p text with "&&" for each '&' that marks no letter, as in "Save & exit", so Qt shows it.
// An '&' before a letter with no case, as in the Chinese catalog's "&语言", is dropped.
static QString literalAmpersands(const QString &text)
{
    QString out;

    for (int i = 0; i < text.size(); i++) {
        if (text[i] != '&') {
            out += text[i];
        } else if (i + 1 < text.size() && (text[i + 1] == '&' || isCased(text[i + 1]))) {
            out += text.mid(i, 2);
            i++;
        } else if (i + 1 < text.size() && text[i + 1].isLetter()) {
            continue;
        } else {
            out += "&&";
        }
    }

    return out;
}

// Does @p text hold letters, but none that can be an Alt letter, as a Chinese or Japanese text?
static bool uncased(const QString &text)
{
    bool letters = false;

    for (const QChar c : text) {
        if (isCased(c)) {
            return false;
        }

        letters = letters || c.isLetter();
    }

    return letters;
}

// Returns @p text with "(&X)" before its trailing colon or ellipsis, as Chinese and Japanese Windows programs do.
// @p text must hold a letter.
static QString withLetterSuffix(const QString &text, QChar letter)
{
    int end = text.size();

    while (QString(":\uFF1A.\u2026 ").contains(text[end - 1])) {
        end--;
    }

    return text.left(end) + "(&" + letter + ")" + text.mid(end);
}

#ifdef Q_OS_MACOS
static const bool letterSuffix = false;
#else
static const bool letterSuffix = true;
#endif

enum { Nobody = -2, Catalog = -1 };

// Gives @p texts[i] a letter, moving the texts that hold its letters to other free ones if needed.
// Returns false and changes nothing when no letter can be freed. @p seen holds the letters this search already tried.
// @p owner maps an upper-case letter, as QKeySequence::mnemonic() matches it, to the text that holds it or to Catalog.
static bool place(int i, const QStringList &texts, QList<int> &at, QHash<QChar, int> &owner, QSet<QChar> &seen)
{
    for (int k = 0; k < texts[i].size(); k++) {
        const QChar c = texts[i][k].toUpper();

        if (!isCased(c) || seen.contains(c)) {
            continue;
        }

        seen.insert(c);
        const int holder = owner.value(c, Nobody);

        if (holder == Nobody || (holder != Catalog && place(holder, texts, at, owner, seen))) {
            at[i] = k;
            owner[c] = i;
            return true;
        }
    }

    return false;
}

// Returns the first letter of the English catalog text shown as @p text, or a null letter.
static QChar englishLetter(const QString &text)
{
    for (const QChar c : cTranslator::englishOf(text)) {
        if (c.isLetter()) {
            return c.toUpper();
        }
    }

    return QChar();
}

QStringList withMnemonics(const QList<QPair<QString, QChar> > &items)
{
    QStringList texts;
    QList<int> at; // where each text's new letter goes, or -1
    QHash<QChar, int> owner;

    // The catalog's own letters are reserved first, so no earlier text takes them.
    for (const QPair<QString, QChar> &item : items) {
        const QString text = literalAmpersands(item.first);
        const int given = givenMnemonic(text);

        if (given >= 0) {
            owner[text[given].toUpper()] = Catalog;
        }

        texts << text;
        at << -1;
    }

    // Each text takes its preferred letter, else its first free one.
    for (int i = 0; i < texts.size(); i++) {
        if (givenMnemonic(texts[i]) >= 0) {
            continue;
        }

        const QChar want = items[i].second.toUpper();

        for (int k = 0; k < texts[i].size(); k++) {
            if (isCased(texts[i][k]) && texts[i][k].toUpper() == want && !owner.contains(want)) {
                at[i] = k;
                break;
            }
        }

        for (int k = 0; k < texts[i].size() && at[i] < 0; k++) {
            if (isCased(texts[i][k]) && !owner.contains(texts[i][k].toUpper())) {
                at[i] = k;
                break;
            }
        }

        if (at[i] >= 0) {
            owner[texts[i][at[i]].toUpper()] = i;
        }
    }

    // A text left without one may take a letter from a text that can move to another.
    for (int i = 0; i < texts.size(); i++) {
        if (at[i] < 0 && givenMnemonic(texts[i]) < 0) {
            QSet<QChar> seen;
            place(i, texts, at, owner, seen);
        }
    }

    // These come last, so cased texts keep their letters. macOS shows no Alt letter, so "(X)" would be noise there.
    for (int i = 0; i < texts.size() && letterSuffix; i++) {
        if (!uncased(texts[i])) {
            continue;
        }

        QString candidates = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        const QChar want = items[i].second.isNull() ? englishLetter(items[i].first) : items[i].second.toUpper();

        if (candidates.contains(want)) {
            candidates.prepend(want);
        }

        for (const QChar c : candidates) {
            if (!owner.contains(c)) {
                owner[c] = i;
                texts[i] = withLetterSuffix(texts[i], c);
                break;
            }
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
static const char *const textBefore = "_mnemonicTextBefore";
static const char *const textSet = "_mnemonicTextSet";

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
            if (!widgets.contains(w) && !mnemonicText(w).isEmpty() && !w->property("noMnemonic").toBool()) {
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
        const QString own = text == w->property(textSet).toString() ? w->property(textBefore).toString() : text;
        items << qMakePair(own, QChar());
    }

    const QStringList texts = withMnemonics(items);

    for (int i = 0; i < widgets.size(); i++) {
        const int item = taken.size() + i;
        widgets[i]->setProperty(textBefore, items[item].first);
        widgets[i]->setProperty(textSet, texts[item]);
        setMnemonicText(widgets[i], texts[item]);
    }
}

void forgetMnemonics(QWidget *scope)
{
    for (QWidget *w : QList<QWidget *> {scope} + scope->findChildren<QWidget *>()) {
        if (w->property(textSet).isValid()) {
            if (mnemonicText(w) == w->property(textSet).toString()) {
                setMnemonicText(w, w->property(textBefore).toString());
            }

            w->setProperty(textBefore, QVariant());
            w->setProperty(textSet, QVariant());
        }
    }
}
