// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef SCANRULES_H
#define SCANRULES_H

#include <QString>
#include <QStringList>

#include <httrack-library.h>

/// WinHTTrack's Images, Archives and Movies presets, so a rule set made there ticks the same boxes.
extern const char rulePresetImages[];
extern const char rulePresetArchives[];
extern const char rulePresetMovies[];

/// Is @p c a blank hts_scan_token() ends a word on?
bool isEngineBlank(QChar c);

/// Splits @p text into words as the engine splits scan rules, on blanks.
QStringList engineWords(const QString &text);

/// Returns the first address of the Web Addresses box @p box that HTTrack cannot copy, or a null string.
/// Its scheme is not http, https, ftp or file, or it has no host or a bad port. @p at, if set, gets its offset.
/// Rules, and the word after an option, are not checked.
QString refusedAddress(const QString &box, int *at = nullptr);

/// Does @p box hold every rule of @p preset? An empty preset is never held.
bool rulesHoldPreset(const QString &box, const QString &preset);

/// Returns @p box without each whole-word copy of @p rules. Other rules keep their spacing, and empty lines go.
QString withoutRules(const QString &box, const QStringList &rules);

/// Returns @p box without the rules of @p preset, plus @p preset on its own line when @p checked.
QString applyRulePreset(const QString &box, const QString &preset, bool checked);

/// Makes in @p rules one rule per keyword of @p field (split on blanks or commas) for combo criterion
/// @p type (0-10), signed '+' if @p accept, else '-'. @return false if a keyword cannot make a rule, or there is none.
bool rulesForKeywords(int type, bool accept, const QString &field, QStringList &rules);

/// Returns @p box without any copy of @p rules under either sign, then @p rules, one per line.
QString addRules(const QString &box, const QStringList &rules);

/// Returns @p word as a message box may show it: only printable ASCII, letters and numbers as typed, any other
/// character as <U+XXXX>. A word over 1000 characters is cut there, then a space and @p notShown follow, with
/// %1 set to the number of characters cut.
QString shownLaunchWord(const QString &word, const QString &notShown);

/// Returns the first word of @p field the engine command line would refuse, as shownLaunchWord() shows it, or "".
QString refusedLaunchWord(const QString &field, const QString &notShown);

/// Returns every word of @p field that hts_words_dangerous() marks, each as shownLaunchWord() shows it.
/// The list is empty only when no word is dangerous.
QStringList dangerousLaunchWords(const QString &field, const QString &notShown);

/// Returns the first @p max of @p words for display, each between U+202D and U+202C, then @p andMore with %1 set
/// to the count left out, if any. A blank line separates them.
QString launchWordList(const QStringList &words, const QString &andMore, int max = 10);

#endif
