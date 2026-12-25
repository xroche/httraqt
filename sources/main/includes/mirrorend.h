// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef MIRROREND_H
#define MIRROREND_H

#include <QString>
#include <httrack-library.h>

/// Each way a mirror can end, as the finish page tells them apart.
enum class MirrorEnd { Complete, Capped, Stopped, RolledBack, Failed };

/// How did the mirror that ran on @p opt end?
/// Call it after hts_main2() returned and before hts_free_opt().
MirrorEnd readMirrorEnd(httrackp *opt);

/// Returns the engine's own message for why the mirror on @p opt failed or rolled back, or "" when it gave none.
/// Call it after hts_main2() returned and before hts_free_opt().
QString readMirrorError(httrackp *opt);

/// Returns the engine's reason name for how the mirror on @p opt ended, such as "dns", or "" when it gave none.
/// Call it after hts_main2() returned and before hts_free_opt().
QString readMirrorReason(httrackp *opt);

/// Returns the translated finish page text for the engine reason name @p reason, or "" for an unknown one.
QString mirrorReasonText(const QString &reason);

/// Returns the translator id of the finish page text for @p end.
int mirrorEndTextId(MirrorEnd end);

/// Should the next run offer to continue this mirror from its cache?
bool mirrorEndResumable(MirrorEnd end);

/// Returns the translator id of the text whose first line titles the window when a mirror ends as @p end.
int mirrorEndTitleId(MirrorEnd end);

#endif
