// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef MNEMONIC_H
#define MNEMONIC_H

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

/// Returns the texts of one menu with Alt letters, as WinHTTrack's English menus have.
/// Each pair is a text and its preferred letter. The text gets its preferred letter when it holds it,
/// else its first letter no earlier text took. A null letter leaves the text without one.
/// A text that already holds an '&' letter, as some catalog texts do, stays as it is and reserves that letter.
QStringList withMnemonics(const QList<QPair<QString, QChar> > &items);

#endif
