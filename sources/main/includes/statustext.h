// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef STATUSTEXT_H
#define STATUSTEXT_H

#include <QString>

/// Returns the progress page's status line. @p blinkOn is the visible half of the paused blink.
/// @p phase is hts_is_testing() while @p parsing. An unknown phase keeps @p shown.
QString statusText(bool stopping, bool paused, bool blinkOn, bool parsing, int phase, const QString &shown);

#endif
