// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <memory>
#include <vector>
#include <QByteArray>
#include <QTimer>
#include "addurls.h"

static bool queueUrls(httrackp *opt, const QStringList &urls)
{
    std::vector<QByteArray> bytes;
    std::vector<char*> list;

    for (const QString &u : urls) {
        bytes.push_back(u.toUtf8());
    }

    for (QByteArray &b : bytes) {
        list.push_back(b.data());
    }

    list.push_back(nullptr);
    // The engine copies the list.
    return hts_addurl(opt, list.data()) != 0;
}

void addUrlsToMirror(QObject *ctx, const std::function<httrackp*()> &liveOpt, const QStringList &urls,
                     const std::function<void()> &resume, const std::function<void(AddUrlsResult)> &done,
                     int tries, int intervalMs)
{
    httrackp *const o = liveOpt();

    // A timeout withdraws the whole pending list, so a second add must not join a first one.
    if (o == nullptr || hts_addurl(o, nullptr) || !queueUrls(o, urls)) {
        done(AddUrlsResult::Refused);
        return;
    }

    resume();

    QTimer *timer = new QTimer(ctx);
    auto left = std::make_shared<int>(tries);
    timer->setInterval(intervalMs);
    QObject::connect(timer, &QTimer::timeout, ctx, [timer, liveOpt, done, left]() {
        httrackp *const live = liveOpt();
        AddUrlsResult res;

        if (live == nullptr) {
            res = AddUrlsResult::Refused;
        } else if (!hts_addurl(live, nullptr)) {
            res = AddUrlsResult::Added;
        } else if (--*left > 0) {
            return;
        } else {
            (void) hts_resetaddurl(live);
            res = AddUrlsResult::TimedOut;
        }

        timer->stop();
        timer->deleteLater();
        done(res);
    });
    timer->start();
}
