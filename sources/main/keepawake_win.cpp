// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <windows.h>
#include "keepawake.h"

// The state belongs to the calling thread, so start and stop must run on the same one.
static bool held = false;

bool keepAwakeStart()
{
    if (!held) {
        held = SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED) != 0;
    }

    return held;
}

void keepAwakeStop()
{
    if (held) {
        SetThreadExecutionState(ES_CONTINUOUS);
        held = false;
    }
}
