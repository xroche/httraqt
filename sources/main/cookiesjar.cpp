// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/cookiesjar.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

QString cookiesJarPath(const QString &projectDir)
{
    // In hts-cache, because the engine preloads a cookies.txt in the project itself even when the field is cleared.
    return projectDir.isEmpty() ? QString() : QDir(projectDir).filePath("hts-cache/cookies.txt");
}


bool copyCookiesJar(const QString &chosen, const QString &jar)
{
    const QFileInfo from(chosen), to(jar);

    if (chosen.isEmpty() || jar.isEmpty() || !from.isFile()) {
        return false;
    }

    if (to.exists() && from.canonicalFilePath() == to.canonicalFilePath()) {
        return true;
    }

    if (!QDir().mkpath(to.absolutePath()) || (to.exists() && !QFile::remove(jar))) {
        return false;
    }

    return QFile::copy(chosen, jar);
}
