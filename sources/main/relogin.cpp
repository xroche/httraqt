// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QByteArray>
#include <QElapsedTimer>
#include <QMutexLocker>
#include <QTimer>

#include "relogin.h"

bool reloginWanted(const char *bundle, const char *bundleUrl, bool hitsLogin, bool looksLikeLogin, bool bot,
                   const char *target)
{
    const bool web = qstrnicmp(target, "http://", 7) == 0 || qstrnicmp(target, "https://", 8) == 0;
    return bundle != nullptr && bundleUrl != nullptr && bundleUrl[0] != '\0' && web
           && (hitsLogin || looksLikeLogin || bot);
}

QTimer *waitForReload(QObject *parent, unsigned int before,
                      const std::function<bool(unsigned int *done, QString *why)> &status,
                      const std::function<void(ReloadEnd end, const QString &why)> &done, int limitMs)
{
    QTimer *timer = new QTimer(parent);
    QElapsedTimer clock;

    clock.start();
    QObject::connect(timer, &QTimer::timeout, timer, [timer, before, status, done, limitMs, clock]() {
        unsigned int count = before;
        QString why;
        const bool loaded = status(&count, &why);
        ReloadEnd end = loaded ? ReloadEnd::Loaded : ReloadEnd::Failed;

        if (count == before) {
            if (!clock.hasExpired(limitMs)) {
                return;
            }

            end = ReloadEnd::TimedOut;
        }

        timer->stop();
        timer->deleteLater();
        done(end, why);
    });
    timer->start(100);
    return timer;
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
