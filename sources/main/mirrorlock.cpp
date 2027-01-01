// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>
#include "mirrorlock.h"
#include "projectfiles.h"

static QString lockDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/mirrors";
}

// Without it, a lock older than 30 seconds counts as stale even while its process runs.
static std::unique_ptr<QLockFile> makeLock(const QString &file)
{
    auto lock = std::make_unique<QLockFile>(file);
    lock->setStaleLockTime(0);
    return lock;
}

void MirrorLock::hold(const QString &folder)
{
    release();
    const QString base = lockDir() + "/" + QUuid::createUuid().toString(QUuid::WithoutBraces);

    if (!QDir().mkpath(lockDir())) {
        return;
    }

    // Lock first, so a reader that finds the path also finds the lock.
    lock = makeLock(base + ".lock");

    if (!lock->tryLock(0)) {
        lock.reset();
        return;
    }

    QSaveFile path(base + ".path");

    if (path.open(QIODevice::WriteOnly) && path.write(folder.toUtf8()) == folder.toUtf8().size() && path.commit()) {
        pathFile = base + ".path";
    }
}

void MirrorLock::release()
{
    if (!pathFile.isEmpty()) {
        QFile::remove(pathFile);
        pathFile.clear();
    }

    lock.reset();
}

bool mirrorRunsIn(const QString &folder)
{
    const QDir dir(lockDir());

    for (const QString &name : dir.entryList({"*.lock"}, QDir::Files)) {
        const QString base = dir.filePath(name.chopped(5));
        QFile path(base + ".path");
        const QString mirrored = path.open(QIODevice::ReadOnly) ? QString::fromUtf8(path.readAll()) : QString();

        if (!mirrored.isEmpty() && !folderHolds(folder, mirrored)) {
            continue;
        }

        // A lock we can take belongs to a process that ended, maybe by a crash, so both files go.
        const std::unique_ptr<QLockFile> probe = makeLock(base + ".lock");

        if (probe->tryLock(0)) {
            QFile::remove(base + ".path");
        } else if (!mirrored.isEmpty() && probe->error() == QLockFile::LockFailedError) {
            return true;
        }
    }

    return false;
}
