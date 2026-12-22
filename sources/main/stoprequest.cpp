// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "stoprequest.h"

bool requestStop(httrackp *opt, int &softRequested)
{
    const bool again = softRequested != 0;

#ifdef HTTRACK_VERSION_NUMBER
    // The engine counts the calls, so only a second call cuts the transfers.
    hts_request_stop(opt, HTS_FALSE);
#else

    if (!again) {
        hts_request_stop(opt, 0);
    }

#endif
    softRequested = 1;
    return again;
}

bool mirrorStoppable(const httrackp *opt, bool ended, bool stopAsked)
{
    return opt != NULL && !ended && !stopAsked;
}
