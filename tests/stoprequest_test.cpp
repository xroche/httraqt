// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "stoprequest.h"

int main()
{
#ifndef HTTRACK_VERSION_NUMBER
    return 77; // httrack 3.52.0 has no hts_stop_requested
#else
    hts_init();
    httrackp *opt = hts_create_opt();
    int soft = 0;
    int failures = 0;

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
