// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "mirrorend.h"

bool mirrorCompleted(httrackp *opt, bool stopPressed)
{
#ifdef HTTRACK_VERSION_NUMBER
    (void) stopPressed;
    // A mirror that gave up, hit a cap or never started is not complete.
    return opt != NULL && hts_mirror_completed(opt) == HTS_TRUE;
#else
    (void) opt;
    return !stopPressed;
#endif
}
