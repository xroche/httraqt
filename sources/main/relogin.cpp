// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QMutexLocker>
#include <QRegularExpression>
#include <QStringList>

#include "relogin.h"

// The engine keeps HTS_BUNDLE_SUFFIX out of its public headers, so it is repeated here.
static const QString bundleSuffix = QStringLiteral("#httrack-bundle=");

bool reloginWanted(bool hasBundle, bool hitsLogin, bool looksLikeLogin, bool bot)
{
    return hasBundle && (hitsLogin || looksLikeLogin || bot);
}

QUrl reloginOpenUrl(const QString &url, const QString &location, bool bot)
{
    const QUrl base(url.contains("://") ? url : "http://" + url);

    if (bot) {
        return base;
    }

    return base.resolved(QUrl(location));
}

QString reloginStartAddress(const QString &urls, const QString &name)
{
    if (name.isEmpty()) {
        return QString();
    }

    const QString suffix = bundleSuffix + name;

    for (const QString &word : urls.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
        if (word.endsWith(suffix)) {
            return word.left(word.size() - suffix.size());
        }
    }

    return QString();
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
