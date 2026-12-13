// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef MIRROREND_H
#define MIRROREND_H

#include <httrack-library.h>

/// Did the mirror that ran on @p opt reach the end of its crawl?
/// Call it after hts_main2() returned and before hts_free_opt().
/// @p stopPressed tells whether the user pressed Stop, the only hint httrack 3.52.0 gives.
bool mirrorCompleted(httrackp *opt, bool stopPressed);

#endif
