// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LIVEEDIT_H
#define LIVEEDIT_H

#include <functional>
#include <optional>
#include <QString>
#include <QStringList>

#include <httrack-library.h>

#ifdef HTTRACK_VERSION_NUMBER
/// Returns the scan rules the engine takes from the rule box @p box at launch, or nothing if it cannot read the box.
/// Options, addresses and rules the engine would refuse are left out.
std::optional<QStringList> scanRulesOf(const QString &box);

/// Returns the words of the rule box @p box the engine refuses at launch, as typed. An unreadable box gives none.
QStringList droppedScanWords(const QString &box);

/// Returns the words droppedScanWords() gives for box @p after but not for box @p before.
QStringList newDroppedScanWords(const QString &before, const QString &after);
#endif

/// Replaces the running mirror's scan rules with @p rules. Returns false if the engine refuses them.
bool setLiveScanRules(httrackp *opt, const QStringList &rules);

/// Sends the scan rules of box @p after to the mirror if they differ from those of @p before.
/// Returns false if the engine refused them, or cannot read @p after. Sends nothing on httrack 3.52.0.
bool sendChangedRules(httrackp *opt, const QString &before, const QString &after);

/// Which options did not apply as asked?
struct LiveReport {
    QStringList refused; ///< not applied
    QStringList lowered; ///< applied, but lowered to an anti-abuse cap
};

#ifdef HTTRACK_VERSION_NUMBER
/// Sends with @p set each @p after entry that differs from @p applied, and records in @p applied those the mirror took.
LiveReport sendChangedOptions(QStringList &applied, const QStringList &after,
                              const std::function<hts_live_result(const QString &)> &set);
#endif

#endif
