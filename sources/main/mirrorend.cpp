// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "mirrorend.h"

bool mirrorCompleted(httrackp *opt, bool stopPressed)
{
#ifdef HTTRACK_VERSION_NUMBER
    (void) stopPressed;
    return opt != NULL && hts_mirror_completed(opt) == HTS_TRUE;
#else
    (void) opt;
    return !stopPressed;
#endif
}
