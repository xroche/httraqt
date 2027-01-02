// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>
#ifndef Q_OS_WIN
#include <fcntl.h>
#include <cstdio>
#include <sys/file.h>
#include <unistd.h>
#endif
#include "mirrorlock.h"
#include "projectfiles.h"

// Each mirror is a pair: <uuid>.lock, held open while it runs, and <uuid>.path, the mirrored folder in UTF-8.
// The system frees the hold when the process ends, so a process id is never needed.
static QString lockDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/mirrors";
}

// This process's own marks, which NFS would let it lock a second time.
static QSet<QString> &ownLocks()
{
    static QSet<QString> locks;
    return locks;
}

// Is the lock file held by a live process? If not, it is deleted.
static bool lockHeld(const QString &file)
{
    if (ownLocks().contains(file)) {
        return true;
    }

#ifdef Q_OS_WIN
    // An open file cannot be deleted, because Qt opens files without FILE_SHARE_DELETE.
    return QFile::exists(file) && !QFile::remove(file);
#else
    const int fd = ::open(QFile::encodeName(file).constData(), O_RDWR | O_CLOEXEC); // NFS locks only a file open for writing

    if (fd < 0) {
        return false;
    }

    const bool held = ::flock(fd, LOCK_EX | LOCK_NB) != 0;

    if (!held) {
        ::unlink(QFile::encodeName(file).constData());
    }

    ::close(fd);
    return held;
#endif
}

MirrorLock::~MirrorLock()
{
    release();
}

void MirrorLock::hold(const QString &folder)
{
    release();

    const QString base = lockDir() + "/" + QUuid::createUuid().toString(QUuid::WithoutBraces);

    // The folder is written before the lock appears, so a reader never skips a live mark that names none yet.
    // Another window has another working folder, so a relative base path must not reach the file.
    const QByteArray absolute = QFileInfo(folder).absoluteFilePath().toUtf8();
    QSaveFile path(base + ".path");
    bool written = false;

    // A run leaves nothing on disk, so release() removes the folders made here.
    for (QString dir = lockDir(); !QFileInfo::exists(dir) && dir != QFileInfo(dir).path(); dir = QFileInfo(dir).path()) {
        madeDirs << dir;
    }

    // A second try, because another window's release() can remove the empty folder after mkpath.
    for (int attempt = 0; attempt < 2 && !written; attempt++) {
        written = QDir().mkpath(lockDir()) && path.open(QIODevice::WriteOnly) && path.write(absolute) == absolute.size()
                  && path.commit();
    }

    if (!written) {
        qWarning("HTTraQt: cannot write %s, so other windows cannot see this mirror", qPrintable(path.fileName()));
        release();
        return;
    }

    pathFile = base + ".path";
#ifdef Q_OS_WIN
    lock.setFileName(base + ".lock");
    const bool held = lock.open(QIODevice::WriteOnly | QIODevice::NewOnly);
#else
    // Locked under a name no reader looks at, so a reader never sees it unlocked. QFile::rename would close it.
    lock.setFileName(base + ".new");
    const bool held = lock.open(QIODevice::WriteOnly | QIODevice::NewOnly) && ::flock(lock.handle(), LOCK_EX | LOCK_NB) == 0
                      && ::rename(QFile::encodeName(base + ".new").constData(), QFile::encodeName(base + ".lock").constData()) == 0;
#endif

    if (!held) {
        qWarning("HTTraQt: cannot lock %s, so other windows cannot see this mirror", qPrintable(base));
        const bool made = lock.isOpen();
        lock.close();

        if (made) {
            QFile::remove(lock.fileName());
        }

        release();
        return;
    }

    lockName = base + ".lock";
    ownLocks().insert(lockName);
}

void MirrorLock::release()
{
    if (!pathFile.isEmpty()) {
        QFile::remove(pathFile);
        pathFile.clear();
    }

    // Windows deletes no open file.
    lock.close();

    if (!lockName.isEmpty()) {
        ownLocks().remove(lockName);
        QFile::remove(lockName);
        lockName.clear();
    }

    // rmdir() keeps a folder that is not empty.
    QDir().rmdir(lockDir());

    for (const QString &dir : std::as_const(madeDirs)) {
        QDir().rmdir(dir);
    }

    madeDirs.clear();
}

bool mirrorRunsIn(const QString &folder)
{
    const QDir dir(lockDir());

    for (const QString &name : dir.entryList({"*.lock"}, QDir::Files)) {
        const QString base = dir.filePath(QFileInfo(name).completeBaseName());
        QFile path(base + ".path");
        const QString mirrored = path.open(QIODevice::ReadOnly) ? QString::fromUtf8(path.readAll()) : QString();
        path.close();

        if (!mirrored.isEmpty() && !folderHolds(folder, mirrored)) {
            continue;
        }

        if (!lockHeld(base + ".lock")) {
            QFile::remove(base + ".path");
        } else if (!mirrored.isEmpty()) {
            return true;
        }
    }

    return false;
}
