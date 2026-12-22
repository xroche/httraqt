// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "sessionend.h"

bool sessionEndStops(const httrackp *opt, bool ended, int softRequested)
{
    return opt != NULL && !ended && softRequested == 0;
}
