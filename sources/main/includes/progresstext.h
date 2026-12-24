// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef PROGRESSTEXT_H
#define PROGRESSTEXT_H

#include <QString>

/// Returns the elapsed time as the progress page shows it, for example "1h02min03s".
QString elapsedTimeText(int seconds);

/// Returns the current and the average transfer rate in bytes per second, as
/// "<current> (<average>)" with a unit on each, for example "12,29KiB/s (10,09KiB/s)".
QString transferRateText(long current, long average);

#endif
