// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef MNEMONIC_H
#define MNEMONIC_H

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

class QWidget;

/// Returns the texts of one menu with Alt letters, as WinHTTrack's English menus have.
/// Each pair is a text and its preferred letter. The text gets its preferred letter when it holds it,
/// else its first letter no earlier text took. A null letter means no preferred letter.
/// A text left with no free letter takes one from an earlier text that can move to another of its own.
/// Only letters with a case can be Alt letters, so Chinese and Japanese texts get none.
/// A text that already holds an '&' letter, as some catalog texts do, stays as it is and reserves that letter.
QStringList withMnemonics(const QList<QPair<QString, QChar> > &items);

/// Gives Alt letters to the buttons, checkable group boxes and labels with a buddy in @p scopes, the scope widgets
/// included, so no two share one. The letters of @p taken, such as the menu bar's, are not used.
/// Call it again after the texts change: it never adds a second '&' to a text it lettered.
void giveMnemonics(const QList<QWidget *> &scopes, const QStringList &taken = QStringList());

#endif
