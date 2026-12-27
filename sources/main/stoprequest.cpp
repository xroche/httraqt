// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "stoprequest.h"

void requestStop(httrackp *opt, std::atomic<bool> &softRequested, std::atomic<bool> &abortRequested)
{
    if (softRequested) {
        abortRequested = true;
    }

    // As in WinHTTrack, keep the resume data, because the user may continue a stopped mirror.
    hts_request_stop(opt, HTS_TRUE);
    softRequested = true;
}

bool mirrorStoppable(const httrackp *opt, bool ended, bool stopAsked)
{
    return opt != nullptr && !ended && !stopAsked;
}

bool skipParse(httrackp *opt, int row, bool scanningShown)
{
    // Only the first row turns into the scanning row.
    if (row != 0 || !scanningShown) {
        return false;
    }

    // Phases 3 to 6 parse nothing, and a cancel set there would cut the next page parsed.
    if (hts_is_parsing(opt, -1) && hts_is_testing(opt) <= 1) {
        // Like WinHTTrack, this also cuts a running link test and drops the page's remaining links.
        hts_cancel_parsing(opt);
    }

    return true;
}
