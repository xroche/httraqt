// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "stoprequest.h"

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

    int soft = 0;

    if (requestStop(opt, soft) || soft != 1 || !hts_stop_requested(opt)) {
        std::printf("FAIL: the first press asks for a stop and is not the second\n");
        failures++;
    }

    const int finish = opt->state.stop;

    if (!requestStop(opt, soft) || opt->state.stop <= finish) {
        std::printf("FAIL: the second press raises the engine's stop level\n");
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
