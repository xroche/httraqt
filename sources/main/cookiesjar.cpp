// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/cookiesjar.h"
#include "includes/projectfiles.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

std::optional<QString> copyCookiesIntoProject(const QString &chosen, const QString &projectDir)
{
    const QString path = chosen.trimmed();

    if (path.isEmpty()) {
        return QString();
    }

    // Not the project folder itself: the engine preloads a cookies.txt there even when the field is blank.
    const QString jar = QDir(projectDir).filePath("hts-cache/cookies.txt");
    const QFileInfo from(path);

    // Every engine refuses a --cookies-file path of 1024 bytes or more.
    if (projectDir.isEmpty() || jar.toUtf8().size() >= 1024 || !from.isFile()) {
        return std::nullopt;
    }

    // A link at the copy's place would let the engine rewrite the file it points to.
    if (QFileInfo(jar).isSymLink() || from.canonicalFilePath() != QFileInfo(jar).canonicalFilePath()) {
        QDir().mkpath(QFileInfo(jar).absolutePath());
        QFile::remove(jar);

        if (!QFile::copy(path, jar) || !makePrivateFile(jar)) {
            return std::nullopt;
        }
    }

    return jar;
}
