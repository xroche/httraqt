// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "stoprequest.h"

// The user's stop levels in htsopt.h: a first stop lets transfers finish, a second one cuts them.
constexpr int firstStop = 2;
constexpr int cutStop = 3;

int main()
{
    hts_init();
    httrackp *opt = hts_create_opt();
    int failures = 0;

    if (mirrorStoppable(NULL, false, false) || mirrorStoppable(opt, true, false) || mirrorStoppable(opt, false, true)
            || !mirrorStoppable(opt, false, false)) {
        std::printf("FAIL: only a running mirror with no Stop pressed is stoppable\n");
        failures++;
    }

    std::atomic<bool> soft{false};
    std::atomic<bool> aborted{false};
    requestStop(opt, soft, aborted);

    // hts_is_exiting() is 1 only for a stop that keeps the resume data.
    if (!soft || aborted || !hts_stop_requested(opt) || hts_is_exiting(opt) != 1 || opt->state.stop != firstStop) {
        std::printf("FAIL: one press ends the mirror and keeps its resume data\n");
        failures++;
    }

    requestStop(opt, soft, aborted);

    if (!aborted || hts_is_exiting(opt) != 1 || opt->state.stop != cutStop) {
        std::printf("FAIL: a second press aborts, cuts the transfers, and still keeps the resume data\n");
        failures++;
    }

    httrackp *parsingOpt = hts_create_opt();

    if (skipParse(parsingOpt, 0, false) || parsingOpt->state._hts_cancel != 0) {
        std::printf("FAIL: Skip on a first row that shows a transfer cancels that transfer\n");
        failures++;
    }

    parsingOpt->state._hts_in_html_parsing = 1;

    if (skipParse(parsingOpt, 0, false) || parsingOpt->state._hts_cancel != 0) {
        std::printf("FAIL: a parse that started after the refresh is not what Skip pointed at\n");
        failures++;
    }

    if (skipParse(parsingOpt, 1, true) || skipParse(parsingOpt, 13, true) || parsingOpt->state._hts_cancel != 0) {
        std::printf("FAIL: only the first row skips a parse\n");
        failures++;
    }

    if (!skipParse(parsingOpt, 0, true) || parsingOpt->state._hts_cancel != 1) {
        std::printf("FAIL: Skip on the scanning row cancels the parse\n");
        failures++;
    }

    parsingOpt->state._hts_cancel = 0;
    parsingOpt->state._hts_in_html_parsing = 2;

    if (!skipParse(parsingOpt, 0, true) || parsingOpt->state._hts_cancel == 0) {
        std::printf("FAIL: Skip on the scanning row cancels the link test\n");
        failures++;
    }

    // Purge, cache load, start-time wait and socket wait.
    for (int phase = 3; phase <= 6; phase++) {
        parsingOpt->state._hts_cancel = 0;
        parsingOpt->state._hts_in_html_parsing = phase;

        if (!skipParse(parsingOpt, 0, true) || parsingOpt->state._hts_cancel != 0) {
            std::printf("FAIL: Skip in engine phase %d sets a cancel that would cut the next page\n", phase);
            failures++;
        }
    }

    parsingOpt->state._hts_cancel = 0;
    parsingOpt->state._hts_in_html_parsing = 0;

    if (!skipParse(parsingOpt, 0, true) || parsingOpt->state._hts_cancel != 0) {
        std::printf("FAIL: Skip on the scanning row after its parse ended cancels the transfer behind it\n");
        failures++;
    }

    hts_free_opt(parsingOpt);
    hts_free_opt(opt);
    return failures != 0;
}
