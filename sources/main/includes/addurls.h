// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ADDURLS_H
#define ADDURLS_H

#include <functional>
#include <QStringList>
#include <httrack-library.h>

class QObject;

enum class AddUrlsResult {
    Added,    ///< the engine took the addresses
    Refused,  ///< the mirror is gone, or the engine has not taken an earlier list yet
    TimedOut, ///< the engine did not take them in time, so they were withdrawn
};

/// Queues @p urls on the running mirror that @p liveOpt returns, and waits for the engine to take them.
/// @p liveOpt is asked again on each check and may return nullptr once the mirror is gone.
/// @p resume unpauses the crawl, since a paused engine takes nothing.
/// @p done runs once in @p ctx's thread, after the URLs were taken or given up. It should restore the pause.
/// The wait is @p tries checks, @p intervalMs apart.
void addUrlsToMirror(QObject *ctx, const std::function<httrackp*()> &liveOpt, const QStringList &urls,
                     const std::function<void()> &resume, const std::function<void(AddUrlsResult)> &done,
                     int tries = 100, int intervalMs = 100);

#endif
