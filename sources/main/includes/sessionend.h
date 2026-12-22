// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef SESSIONEND_H
#define SESSIONEND_H

#include <httrack-library.h>

/// Should a log-off or shutdown press Stop for the mirror on @p opt?
/// Only a running mirror with no stop asked yet qualifies, because a second press cuts the transfers.
bool sessionEndStops(const httrackp *opt, bool ended, int softRequested);

#endif
