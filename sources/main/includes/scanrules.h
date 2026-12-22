// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef SCANRULES_H
#define SCANRULES_H

#include <QString>
#include <QStringList>

#include <httrack-library.h>

/// Splits @p text into words at the bytes the engine ends a scan rule on.
QStringList engineWords(const QString &text);

/// Does the rule list @p list hold @p rule as a whole word?
bool rulesHoldRule(const QString &list, const QString &rule);

/// Does @p box hold every rule of @p preset? An empty preset is never held.
bool rulesHoldPreset(const QString &box, const QString &preset);

/// Returns @p box without the rules of @p preset, and with @p preset added on its own line when
/// @p checked. The spacing around the rules that stay is kept, and lines left empty are dropped.
QString applyRulePreset(const QString &box, const QString &preset, bool checked);

/// Puts in @p rules the rule that the "Add scan rule" criterion @p type (0 to 10, as in the combo box)
/// makes of each keyword of @p field, signed '+' when @p accept, else '-'. Keywords are separated by
/// blanks or commas. @return false when a keyword cannot make a rule, or when @p field holds none.
bool rulesForKeywords(int type, bool accept, const QString &field, QStringList &rules);

/// Returns the first of @p words that the engine command line would refuse, or an empty string.
/// With an engine older than hts_check_option(), it refuses nothing.
QString refusedLaunchWord(const QStringList &words);

#endif
