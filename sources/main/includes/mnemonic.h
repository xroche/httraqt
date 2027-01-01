// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef MNEMONIC_H
#define MNEMONIC_H

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

class QWidget;

/// Returns the texts of one menu or dialog with Alt letters, as WinHTTrack's English menus have.
/// Each pair is a text and its preferred letter. The text gets its preferred letter when it holds it,
/// else its first letter no earlier text took. A null letter means no preferred letter.
/// A text left with no free letter takes one from an earlier text that can move to another of its own.
/// Only letters with a case can be Alt letters. Except on macOS, a text with no cased letter, such as Chinese or
/// Japanese, gets "(&X)" before its final colon or ellipsis. X is its preferred letter if free, else the first free one.
/// A text that already holds an '&' letter, as some catalog texts do, stays as it is and reserves that letter.
/// An '&' before no letter, as in "Save & exit", becomes "&&" so that it shows.
QStringList withMnemonics(const QList<QPair<QString, QChar> > &items);

/// Gives Alt letters to the buttons, checkable group boxes and labels with a buddy in @p scopes, the scope widgets
/// included, so no two share one. @p taken holds texts that already have their letter, such as the menu bar's.
/// Call it again after the texts change: it never adds a second '&' to a text it lettered.
/// A widget whose "noMnemonic" property is true gets no letter.
/// A text with no cased letter prefers the first letter of its English catalog text.
void giveMnemonics(const QList<QWidget *> &scopes, const QStringList &taken = QStringList());

/// Gives back the texts giveMnemonics() lettered in @p scope, the scope included, and forgets them.
/// Call it before a language change sets new texts, so a new text equal to an old lettered one keeps its own letter.
void forgetMnemonics(QWidget *scope);

#endif
