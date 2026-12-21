// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QMutexLocker>

#include "relogin.h"

bool reloginWanted(bool hasBundle, bool hitsLogin, bool looksLikeLogin, bool bot)
{
    return hasBundle && (hitsLogin || looksLikeLogin || bot);
}

ReloginQueue::ReloginQueue(std::function<void(bool)> setPause) : setPause(std::move(setPause))
{
}

void ReloginQueue::open()
{
    QMutexLocker lock(&mutex);
    queue.clear();
    spent.clear();
    handling = false;
    closed = false;
}

bool ReloginQueue::post(const ReloginRequest &request)
{
    QMutexLocker lock(&mutex);

    if (closed || spent.contains(request.bundle)) {
        return false;
    }

    spent.insert(request.bundle);
    queue.append(request);
    // The engine lets a resume made during the hook win, and next() may have just resumed.
    setPause(true);
    return true;
}

std::optional<ReloginRequest> ReloginQueue::next(bool userPaused)
{
    QMutexLocker lock(&mutex);

    if (queue.isEmpty()) {
        handling = false;
        setPause(userPaused);
        return std::nullopt;
    }

    handling = true;
    return queue.takeFirst();
}

bool ReloginQueue::busy()
{
    QMutexLocker lock(&mutex);
    return handling;
}

void ReloginQueue::close(bool userPaused)
{
    QMutexLocker lock(&mutex);
    queue.clear();
    handling = false;
    closed = true;
    setPause(userPaused);
}

void ReloginQueue::setUserPause(bool userPaused)
{
    QMutexLocker lock(&mutex);
    setPause(userPaused || handling || !queue.isEmpty());
}
