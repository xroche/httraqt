// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QFile>
#include <QTemporaryDir>
#include "enginepause.h"

static int failures = 0;

static void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static void makeLock(const QString &path)
{
    QFile f(path);
    check(f.open(QIODevice::WriteOnly) && f.write("Pause\n") == 6, "write the pause lock");
}

int main()
{
    QTemporaryDir dir;
    const QString lock = dir.filePath("hts-paused.lock");
    int calls = 0;

    // Each predicate gives up after 50 calls, so a broken wait fails rather than hangs.
    makeLock(lock);
    waitEnginePause(lock, [&calls, &lock]() {
        if (++calls == 50) {
            QFile::remove(lock);
        }

        return calls < 3;
    });
    check(calls == 3, "the wait ends when the predicate turns false");
    check(!QFile::exists(lock), "the lock is removed when the predicate turns false");

    makeLock(lock);
    calls = 0;
    waitEnginePause(lock, [&calls, &lock]() {
        if (++calls == 3) {
            QFile::remove(lock);
        }

        return calls < 50;
    });
    check(calls == 3, "the wait ends when the lock vanishes");

    calls = 0;
    waitEnginePause(lock, [&calls]() {
        return ++calls < 50;
    });
    check(calls == 0, "a missing lock never blocks");

    if (failures == 0) {
        std::printf("enginepause: all checks passed\n");
    }

    return failures != 0;
}
