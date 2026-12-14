// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDir>
#include "resourcedirs.h"

QStringList resourceRoots(const QString &appDir)
{
    // The bundle comes first, so an older install under /usr/local cannot shadow it.
    return QStringList() << appDir + "/../Resources" << "/usr/share/httraqt" << "/usr/local/share/httraqt" << appDir;
}

QString findResourceDir(const QStringList &roots, const QString &sub)
{
    for (const QString &root : roots) {
        const QString dir = root + "/" + sub + "/";

        if (QDir(dir).exists()) {
            return dir;
        }
    }

    return QString();
}
