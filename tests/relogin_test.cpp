// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "relogin.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

int main()
{
    // A host with no bundle never pauses, whatever the engine guessed.
    expect(!reloginWanted(false, true, true, true), "no bundle, no re-login");
    expect(!reloginWanted(true, false, false, false), "a plain redirect is no login wall");
    expect(reloginWanted(true, true, false, false), "a hit of the login page");
    expect(reloginWanted(true, false, true, false), "a guessed login page");
    expect(reloginWanted(true, false, false, true), "a bot challenge");

    QList<bool> pauses;
    ReloginQueue q([&pauses](bool paused) {
        pauses << paused;
    });
    const ReloginRequest a{"example.com", "", QUrl("https://example.com/login")};
    const ReloginRequest b{"example.net", "", QUrl("https://example.net/login")};

    expect(!q.post(a), "a queue not yet open refuses");
    q.open();
    expect(q.post(a) && q.post(b) && pauses == QList<bool>({true, true}), "two bundles queue, and each pauses");
    expect(!q.post(a) && pauses.size() == 2, "a bundle has one re-login per crawl");
    pauses.clear();
    q.setUserPause(false);
    expect(pauses == QList<bool>({true}), "unpausing keeps a login wall paused");

    pauses.clear();
    expect(q.next(false)->bundle == "example.com" && q.busy(), "the first wall is handled first");
    expect(q.next(false)->bundle == "example.net" && pauses.isEmpty(), "taking a wall never resumes");
    q.setUserPause(false);
    expect(pauses == QList<bool>({true}), "unpausing keeps a handled wall paused");
    expect(!q.next(true) && !q.busy(), "no wall left");
    expect(pauses == QList<bool>({true, true}), "the user's pause outlives the last wall");
    expect(!q.next(false) && pauses.last() == false, "with no user pause, the last wall resumes");
    const ReloginRequest c{"example.org", "", QUrl("https://example.org/login")};
    expect(q.post(c) && pauses.last() == true, "a wall posted after that resume pauses again");

    q.open();
    expect(q.post(a) && q.post(b), "a new crawl allows a new re-login");
    expect(q.next(false) && q.busy(), "a wall is handled when the stop comes");
    pauses.clear();
    q.close(false);
    expect(pauses == QList<bool>({false}) && !q.busy() && !q.next(false), "a close drops the walls and resumes");
    pauses.clear();
    expect(!q.post(b) && pauses.isEmpty(), "a closed queue refuses, so the crawl does not pause after a stop");

    if (failures == 0) {
        std::printf("relogin: all passed\n");
    }

    return failures == 0 ? 0 : 1;
}
