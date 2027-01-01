// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef MIRRORLOCK_H
#define MIRRORLOCK_H

#include <memory>
#include <QLockFile>
#include <QString>

/// Tells every HTTraQt process of this user that a mirror runs in a folder.
/// The mark goes with release(), the destructor, or the death of the process.
class MirrorLock
{
    public:
        void hold(const QString &folder);
        void release();

    private:
        std::unique_ptr<QLockFile> lock;
        QString pathFile;
};

/// Does a live HTTraQt process, this one included, mirror into @p folder or a folder inside it?
bool mirrorRunsIn(const QString &folder);

#endif
