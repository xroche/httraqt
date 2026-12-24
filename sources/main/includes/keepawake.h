// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef KEEPAWAKE_H
#define KEEPAWAKE_H

// Call both functions from the GUI thread. As in WinHTTrack, the screen may still turn off.

/// Asks the system not to sleep on idle, and returns true when it holds the request. A second call adds none.
bool keepAwakeStart();

/// Drops the request, if one is held.
void keepAwakeStop();

#endif
