// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef PROGRESSTEXT_H
#define PROGRESSTEXT_H

#include <QString>

/// Returns a byte count with its unit, as WinHTTrack shows it, for example "512,00KiB".
QString byteCountText(qint64 bytes);

/// Returns the elapsed time as the progress page shows it, for example "1h,02min03s".
QString elapsedTimeText(int seconds);

/// Formats bytes/s as "12,29KiB/s (10,09KiB/s)": current, then average.
QString transferRateText(long current, long average);

/// Returns the progress page's status line. @p blinkOn is the visible half of the paused blink.
/// @p phase is hts_is_testing() while @p parsing. An unknown phase keeps @p shown.
QString statusText(bool stopping, bool paused, bool blinkOn, bool parsing, int phase, const QString &shown);

#endif
