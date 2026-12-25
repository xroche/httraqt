// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef STOPREQUEST_H
#define STOPREQUEST_H

#include <httrack-library.h>

/// Ends the mirror on @p opt at once, keeps its resume data, and sets @p softRequested.
void requestStop(httrackp *opt, int &softRequested);

/// Is a mirror running on @p opt with no Stop pressed yet?
bool mirrorStoppable(const httrackp *opt, bool ended, bool stopAsked);

/// Handles Skip on row @p row: on the scanning row (@p scanningShown at the last refresh), cancels the parse or link test.
/// @return false when @p row showed a transfer, which Skip then cancels.
bool skipParse(httrackp *opt, int row, bool scanningShown);

#endif
