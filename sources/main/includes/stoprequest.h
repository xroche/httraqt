// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef STOPREQUEST_H
#define STOPREQUEST_H

#include <atomic>
#include <httrack-library.h>

/// Ends the mirror on @p opt at once, keeps its resume data, and sets @p softRequested.
/// As in WinHTTrack, a press after the first also sets @p abortRequested, and the engine then cuts running transfers.
void requestStop(httrackp *opt, std::atomic<bool> &softRequested, std::atomic<bool> &abortRequested);

/// Is a mirror running on @p opt with no Stop pressed yet?
bool mirrorStoppable(const httrackp *opt, bool ended, bool stopAsked);

/// Handles Skip on row @p row: on the scanning row (@p scanningShown at the last refresh), cancels the parse or link test.
/// @return false when @p row showed a transfer, which Skip then cancels.
bool skipParse(httrackp *opt, int row, bool scanningShown);

#endif
