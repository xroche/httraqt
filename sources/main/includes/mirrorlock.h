// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef MIRRORLOCK_H
#define MIRRORLOCK_H

#include <QFile>
#include <QString>
#include <QStringList>

/// Tells every HTTraQt process of this user that a mirror runs in a folder.
/// release(), the destructor or the end of the process removes the mark. A failure only logs a warning.
class MirrorLock
{
    public:
        ~MirrorLock();
        void hold(const QString &folder);
        void release();

    private:
        QFile lock;
        QString lockName;
        QString pathFile;
        QStringList madeDirs; // deepest first
};

/// Does a live HTTraQt process, this one included, mirror into @p folder or a folder inside it?
/// It also deletes the marks of processes that ended.
bool mirrorRunsIn(const QString &folder);

#endif
