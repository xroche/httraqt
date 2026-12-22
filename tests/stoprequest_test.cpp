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

#ifndef HTTRACK_VERSION_NUMBER
    hts_free_opt(opt);
    return failures != 0 ? 1 : 77; // httrack 3.52.0 has no hts_stop_requested
#else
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

    hts_free_opt(opt);
    return failures != 0;
#endif
}
