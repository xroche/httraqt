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

/// Returns the engine's own message for why the mirror on @p opt failed, or "" when it gave none.
/// Call it after hts_main2() returned and before hts_free_opt().
QString readMirrorError(httrackp *opt);

/// Returns the translator id of the finish page text for @p end.
int mirrorEndTextId(MirrorEnd end);

/// Should the next run offer to continue this mirror from its cache?
bool mirrorEndResumable(MirrorEnd end);

#endif
