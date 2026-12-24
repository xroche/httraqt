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

    httrackp *parse = hts_create_opt();

    if (skipParse(parse, 0) || parse->state._hts_cancel != 0) {
        std::printf("FAIL: Skip with no parse running cancels a transfer\n");
        failures++;
    }

    parse->state._hts_in_html_parsing = 1;

    if (skipParse(parse, 1) || parse->state._hts_cancel != 0) {
        std::printf("FAIL: only the first row skips a parse\n");
        failures++;
    }

    if (!skipParse(parse, 0) || parse->state._hts_cancel != 1) {
        std::printf("FAIL: Skip on the scanning row cancels the parse\n");
        failures++;
    }

    parse->state._hts_cancel = 0;
    parse->state._hts_in_html_parsing = 2;

    if (!skipParse(parse, 0) || parse->state._hts_cancel == 0) {
        std::printf("FAIL: Skip on the scanning row cancels the link test\n");
        failures++;
    }

    hts_free_opt(parse);
    hts_free_opt(opt);
    return failures != 0;
}
