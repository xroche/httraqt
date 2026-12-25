// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef STOPREQUEST_H
#define STOPREQUEST_H

#include <httrack-library.h>

/// Asks the engine to stop the mirror on @p opt for one Stop press, and sets @p softRequested.
/// The first press lets running transfers finish, and the second cuts them.
/// @return true from the second press on.
bool requestStop(httrackp *opt, int &softRequested);

/// Is a mirror running on @p opt with no Stop pressed yet? A second press would cut its transfers.
bool mirrorStoppable(const httrackp *opt, bool ended, bool stopAsked);

/// Handles Skip on row @p row: on the scanning row (@p scanningShown at the last refresh), cancels the parse or link test.
/// @return false when @p row showed a transfer, which Skip then cancels.
bool skipParse(httrackp *opt, int row, bool scanningShown);

#endif
