// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "stoprequest.h"

bool requestStop(httrackp *opt, int &softRequested)
{
    const bool again = softRequested != 0;

    // The engine counts the calls, so only a second call cuts the transfers.
    hts_request_stop(opt, HTS_FALSE);
    softRequested = 1;
    return again;
}

bool mirrorStoppable(const httrackp *opt, bool ended, bool stopAsked)
{
    return opt != NULL && !ended && !stopAsked;
}

bool skipParse(httrackp *opt, int row)
{
    // Only the first row turns into the scanning row.
    if (row != 0 || !hts_is_parsing(opt, -1)) {
        return false;
    }

    if (hts_is_testing(opt)) {
        hts_cancel_test(opt);
    }

    hts_cancel_parsing(opt);
    return true;
}
