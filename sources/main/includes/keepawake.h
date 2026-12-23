// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef KEEPAWAKE_H
#define KEEPAWAKE_H

// While a mirror runs, the system must not sleep on idle. As in WinHTTrack, the screen may still turn off.
// Each OS has its own keepawake_*.cpp. Call both functions from the GUI thread.

/// Asks the system not to sleep on idle. A second call keeps the one request.
/// Returns true when the system holds the request.
bool keepAwakeStart();

/// Drops the request, if one is held.
void keepAwakeStop();

#endif
