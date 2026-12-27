// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QPointer>
#include <QTimer>
#include <cstdio>
#include "relogin.h"
#include "check.h"

struct WaitResult {
    int calls = 0;
    ReloadEnd end = ReloadEnd::Loaded;
    QString why;
    qint64 ms = 0;
    bool ticking = false; ///< was the timer still running when DONE ran?
};

// Runs waitForReload() with LIMITMS on an engine that counts a reload, loaded as LOADED, at poll READYAT (0: never).
static WaitResult runWait(int limitMs, int readyAt, bool loaded, bool giveUp = false, int busyMs = 0)
{
    WaitResult r;
    QObject owner;
    QEventLoop loop;
    QElapsedTimer clock;
    int polls = 0;
    QPointer<QTimer> timer;

    clock.start();
    timer = waitForReload(&owner, 7, [&polls, readyAt, loaded](unsigned int *done, QString *why) {
        polls++;
        if (readyAt != 0 && polls >= readyAt) {
            *done = 8;
            *why = loaded ? "" : "bad bundle";
        }
        return loaded;
    }, [&r, &loop, &clock, &timer, busyMs](ReloadEnd end, const QString &why) {
        r.calls++;
        r.ticking = timer && timer->isActive();
        r.end = end;
        r.why = why;
        r.ms = clock.elapsed();

        // As a message box would, which does not run the timer's deleteLater().
        if (busyMs > 0) {
            QEventLoop nested;
            QTimer::singleShot(busyMs, &nested, &QEventLoop::quit);
            nested.exec();
        }

        loop.quit();
    }, limitMs);

    if (giveUp) {
        timer->stop();
    }

    QTimer::singleShot(20000, &loop, &QEventLoop::quit);
    loop.exec();
    QTimer::singleShot(300, &loop, &QEventLoop::quit);
    loop.exec(); // a second call would land here
    return r;
}

static void testWaitForReload()
{
    expect(reloginReloadWaitMs == 30000, "the crawl waits 30 s, as WinHTTrack");

    WaitResult r = runWait(5000, 3, true);
    expect(r.calls == 1 && r.end == ReloadEnd::Loaded && r.ms < 2000, "a reload ends the wait");
    r = runWait(5000, 2, false);
    expect(r.calls == 1 && r.end == ReloadEnd::Failed && r.why == "bad bundle", "a failed reload ends the wait");
    r = runWait(400, 0, true);
    expect(r.calls == 1 && r.end == ReloadEnd::TimedOut && r.ms >= 400 && r.ms < 4000, "no reload gives up at the limit");
    r = runWait(5000, 1, true, false, 500);
    expect(r.calls == 1 && !r.ticking, "a slow callback is called once");
    r = runWait(400, 0, true, true);
    expect(r.calls == 0, "a stopped wait never calls back");
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    testWaitForReload();

    const char *bundle = "example.com";
    const char *start = "https://example.com/";
    expect(!reloginWanted(nullptr, start, true, true, true, true), "no bundle, no re-login");
    expect(!reloginWanted(bundle, start, true, false, false, false), "a plain redirect is no login wall");
    expect(reloginWanted(bundle, start, true, true, false, false), "a hit of the login page");
    expect(reloginWanted(bundle, start, true, false, true, false), "a guessed login page");
    expect(reloginWanted(bundle, start, true, false, false, true), "a bot challenge");
    expect(!reloginWanted(bundle, nullptr, true, true, true, true), "no start address");
    expect(!reloginWanted(bundle, "", true, true, true, true), "an empty start address");
    expect(!reloginWanted(bundle, start, false, true, true, true), "a target that is no web page");

    QList<bool> pauses;
    ReloginQueue q([&pauses](bool paused) {
        pauses << paused;
    });
    const ReloginRequest a{"example.com", "", QUrl("https://example.com/login"), QString()};
    const ReloginRequest b{"example.net", "", QUrl("https://example.net/login"), QString()};

    expect(q.post(a) == ReloginPost::Refused, "a queue not yet open refuses");
    q.open();
    expect(q.post(a) == ReloginPost::Queued && q.post(b) == ReloginPost::Queued && pauses == QList<bool>({true, true}),
           "two bundles queue, and each pauses");
    expect(q.post(a) == ReloginPost::Waiting && pauses.size() == 2, "a second wall waits for the queued re-login");
    pauses.clear();
    q.setUserPause(false);
    expect(pauses == QList<bool>({true}), "unpausing keeps a login wall paused");

    pauses.clear();
    expect(q.next(false)->bundle == "example.com" && q.busy(), "the first wall is handled first");
    expect(q.post(a) == ReloginPost::Waiting && q.post(b) == ReloginPost::Waiting,
           "a second wall waits for the open re-login or the queued one");
    expect(q.next(false)->bundle == "example.net" && pauses.isEmpty(), "taking a wall never resumes");
    expect(q.post(a) == ReloginPost::Refused, "a bundle whose re-login is over has no second one");
    expect(q.post(b) == ReloginPost::Waiting, "the bundle being handled still waits");
    q.setUserPause(false);
    expect(pauses == QList<bool>({true}), "unpausing keeps a handled wall paused");
    expect(!q.next(true) && !q.busy(), "no wall left");
    expect(pauses == QList<bool>({true, true}), "the user's pause outlives the last wall");
    expect(!q.next(false) && pauses.last() == false, "with no user pause, the last wall resumes");
    const ReloginRequest c{"example.org", "", QUrl("https://example.org/login"), QString()};
    expect(q.post(b) == ReloginPost::Refused, "with no wall left, no bundle waits");
    expect(q.post(c) == ReloginPost::Queued && pauses.last() == true, "a wall posted after that resume pauses again");

    q.open();
    expect(q.post(a) == ReloginPost::Queued && q.post(b) == ReloginPost::Queued, "a new crawl allows a new re-login");
    expect(q.next(false) && q.busy(), "a wall is handled when the stop comes");
    pauses.clear();
    q.close(false);
    expect(pauses == QList<bool>({false}) && !q.busy() && !q.next(false), "a close drops the walls and resumes");
    pauses.clear();
    expect(q.post(b) == ReloginPost::Refused && pauses.isEmpty(),
           "a closed queue refuses, so the crawl does not pause after a stop");

    if (failures == 0) {
        std::printf("relogin: all passed\n");
    }

    return exitCode();
}
