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
    QString jar = QDir(projectDir).filePath("hts-cache/cookies.txt");
    const QFileInfo from(path);

    // Every engine refuses a --cookies-file path of 1024 bytes or more.
    if (projectDir.isEmpty() || jar.toUtf8().size() >= 1024 || !from.isFile()) {
        return std::nullopt;
    }

    // The engine rewrites the jar at the end, so it must never be a link.
    if (isLinkFile(jar)) {
        return std::nullopt;
    }

    if (from.canonicalFilePath() == QFileInfo(jar).canonicalFilePath()) {
        return makePrivateFile(jar) ? std::optional<QString>(jar) : std::nullopt;
    }

    QFile in(path);
    QDir().mkpath(QFileInfo(jar).absolutePath());

    if (!in.open(QIODevice::ReadOnly) || !writePrivateFile(jar, in.readAll())) {
        return std::nullopt;
    }

    return jar;
}
