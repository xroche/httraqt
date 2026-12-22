// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "sessionend.h"
#include "stoprequest.h"

int main()
{
    hts_init();
    httrackp *opt = hts_create_opt();
    int soft = 0;
    int failures = 0;

    if (sessionEndStops(NULL, false, 0)) {
        std::printf("FAIL: no mirror, no stop\n");
        failures++;
    }

    if (sessionEndStops(opt, true, 0)) {
        std::printf("FAIL: an ended mirror is not stopped\n");
        failures++;
    }

    if (!sessionEndStops(opt, false, soft)) {
        std::printf("FAIL: a running mirror is stopped\n");
        failures++;
    }

    (void) requestStop(opt, soft);

    if (sessionEndStops(opt, false, soft)) {
        std::printf("FAIL: a mirror already stopping is not pressed again, which would cut its transfers\n");
        failures++;
    }

    hts_free_opt(opt);
    return failures != 0;
}
