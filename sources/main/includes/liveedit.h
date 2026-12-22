// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LIVEEDIT_H
#define LIVEEDIT_H

#include <functional>
#include <QString>
#include <QStringList>

#include <httrack-library.h>

/// Returns the first rule of @p rules that hts_filter_rule_ok() refuses, or "".
QString refusedLiveRule(const QString &rules);

/// Replaces the scan rules of the mirror running on @p opt with @p rules. Returns false if the engine refused them.
bool setLiveScanRules(httrackp *opt, const QString &rules);

/// The options a live change could not apply as asked.
struct LiveReport {
    QStringList refused; ///< not applied
    QStringList lowered; ///< applied, but lowered to an anti-abuse cap
};

#ifdef HTTRACK_VERSION_NUMBER
/// Applies with @p set each option of @p after that differs from @p applied, the options the mirror has now.
/// Updates @p applied to what the mirror took. A refused option keeps its old entry, so it is sent again next time.
LiveReport sendChangedOptions(QStringList &applied, const QStringList &after,
                              const std::function<hts_live_result(const QString &)> &set);
#endif

#endif
