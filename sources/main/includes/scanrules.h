// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef SCANRULES_H
#define SCANRULES_H

#include <QString>
#include <QStringList>

#include <httrack-library.h>

/// Splits @p text into words as the engine splits scan rules, on blanks.
QStringList engineWords(const QString &text);

/// Does @p box hold every rule of @p preset? An empty preset is never held.
bool rulesHoldPreset(const QString &box, const QString &preset);

/// Returns @p box without each whole-word copy of @p rules. Other rules keep their spacing, and empty lines go.
QString withoutRules(const QString &box, const QStringList &rules);

/// Returns @p box without the rules of @p preset, plus @p preset on its own line when @p checked.
QString applyRulePreset(const QString &box, const QString &preset, bool checked);

/// Makes in @p rules one rule per keyword of @p field (split on blanks or commas) for combo criterion
/// @p type (0-10), signed '+' if @p accept, else '-'. @return false if a keyword cannot make a rule, or there is none.
bool rulesForKeywords(int type, bool accept, const QString &field, QStringList &rules);

/// Returns @p rules, then @p box without any copy of them under either sign.
QString addRules(const QString &box, const QStringList &rules);

/// Returns @p word as a message box may show it: invisible characters shown as <U+XXXX>, and the middle of a
/// word over 80 characters replaced by "...".
QString shownLaunchWord(const QString &word);

/// Returns @p word with the password of a "scheme://user:password@host" address masked as "***", if the
/// password and user hold only unreserved URL characters and the rest holds no '@'. Returns any other word whole.
QString maskedLogin(const QString &word);

/// Returns @p word with a zero-width space every 20 characters, so a message box can wrap it.
QString wrappableWord(const QString &word);

/// Returns the first word of @p field the engine command line would refuse, as shownLaunchWord() shows it, or "".
QString refusedLaunchWord(const QString &field);

/// Returns every word of @p field that hts_words_dangerous() marks, each as shownLaunchWord() shows it, after
/// maskedLogin() when the word before it is not an option.
/// The list is empty only when no word is dangerous.
QStringList dangerousLaunchWords(const QString &field);

/// Returns the first 10 of @p words made wrappable, one per line, then @p andMore with %1 set to the
/// count left out, if any.
QString launchWordList(const QStringList &words, const QString &andMore);

#endif
