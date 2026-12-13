// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef STOPREQUEST_H
#define STOPREQUEST_H

#include <httrack-library.h>

/// Asks the engine to stop the mirror on @p opt for one Stop press, and sets @p softRequested.
/// The first press lets running transfers finish, and the second cuts them.
/// @return true from the second press on.
bool requestStop(httrackp *opt, int &softRequested);

#endif
