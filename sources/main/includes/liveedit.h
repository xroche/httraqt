// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LIVEEDIT_H
#define LIVEEDIT_H

#include <functional>
#include <QString>
#include <QStringList>

#include <httrack-library.h>

/// Returns the scan rules the engine takes from the rule box @p box, as hts_winprofile_argv() reads it at launch.
/// Options, addresses and rules the engine would refuse are left out.
QStringList scanRulesOf(const QString &box);

/// Replaces the running mirror's scan rules with @p rules. Returns false if the engine refuses them.
bool setLiveScanRules(httrackp *opt, const QStringList &rules);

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
