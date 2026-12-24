// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QFile>
#include <QThread>
#include "enginepause.h"

void waitEnginePause(const QString &lockFile, const std::function<bool()> &keepWaiting)
{
    while (QFile::exists(lockFile) && keepWaiting()) {
        QThread::msleep(100);
    }

    QFile::remove(lockFile);
}
