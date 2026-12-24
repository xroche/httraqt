// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LIVEEDIT_H
#define LIVEEDIT_H

#include <functional>
#include <optional>
#include <QString>
#include <QStringList>

#include <httrack-library.h>

/// Returns the scan rules the engine takes from the rule box @p box at launch, or nothing if it cannot read the box.
/// Options, addresses and rules the engine would refuse are left out.
std::optional<QStringList> scanRulesOf(const QString &box);

/// Returns the words of the rule box @p box the engine refuses at launch, as typed. An unreadable box gives none.
QStringList droppedScanWords(const QString &box);

/// Returns the words droppedScanWords() gives for box @p after but not for box @p before.
QStringList newDroppedScanWords(const QString &before, const QString &after);

/// Replaces the running mirror's scan rules with @p rules. Returns false if the engine refuses them.
bool setLiveScanRules(httrackp *opt, const QStringList &rules);

/// Sends the scan rules of box @p after to the mirror if they differ from those of @p before.
/// Returns false if the engine refused them, or cannot read a changed @p after.
bool sendChangedRules(httrackp *opt, const QString &before, const QString &after);

/// Should OK refuse the live edit of the rule box from @p opened to @p edited, because the engine cannot read it?
bool liveRulesUnreadable(const QString &opened, const QString &edited);

/// Returns the first rule of the edited rule box @p edited that hts_filter_rule_ok() refuses, or nothing if
/// none does or the box still reads @p opened. The mirror refuses the whole list over one such rule.
QString liveRefusedRule(const QString &opened, const QString &edited);

/// Which options did not apply as asked?
struct LiveReport {
    QStringList refused; ///< not applied
    QStringList lowered; ///< applied, but lowered to an anti-abuse cap
};

/// Sends with @p set each @p after entry that differs from @p applied, and records in @p applied those the mirror took.
LiveReport sendChangedOptions(QStringList &applied, const QStringList &after,
                              const std::function<hts_live_result(const QString &)> &set);

#endif
