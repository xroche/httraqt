// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include "projectfiles.h"

QString ProjectRef::dir() const
{
    return baseDir + "/" + name;
}

QString ProjectRef::whtt() const
{
    return dir() + ".whtt";
}

std::optional<ProjectRef> projectFromPath(const QString &path)
{
    if (path.isEmpty()) {
        return std::nullopt;
    }

    const QFileInfo fi(QDir::cleanPath(QDir(QDir::fromNativeSeparators(path)).absolutePath()));
    QString dir = fi.absoluteFilePath();
    const QString file = fi.fileName();
    const QString parent = fi.absolutePath();

    if (file.compare("winprofile.ini", Qt::CaseInsensitive) == 0 && QFileInfo(parent).fileName() == "hts-cache") {
        dir = QFileInfo(parent).absolutePath();
    } else if (file.compare("linprofile.ini", Qt::CaseInsensitive) == 0) {
        dir = parent;
    } else if (file.endsWith(".whtt", Qt::CaseInsensitive)) {
        dir.chop(5);
    } else if (!fi.isDir()) {
        return std::nullopt;
    }

    const QString name = QFileInfo(dir).fileName();

    // A root or drive has no name, and no parent to hold a .whtt.
    if (name.isEmpty() || name == "." || name == "..") {
        return std::nullopt;
    }

    return ProjectRef{QFileInfo(dir).absolutePath(), name};
}

bool isProjectDir(const ProjectRef &project)
{
    const QString dir = project.dir();
    return QFileInfo(dir + "/hts-cache").isDir() || QFileInfo::exists(dir + "/linprofile.ini");
}

bool writeProjectFile(const ProjectRef &project)
{
    QFile f(project.whtt());

    if (f.exists()) {
        return true;
    }

    return f.open(QIODevice::WriteOnly);
}

static bool isLink(const QFileInfo &fi)
{
    return fi.isSymLink() || fi.isJunction();
}

static bool removeEntry(const QFileInfo &fi, QString *failed)
{
    const QString path = fi.absoluteFilePath();
    bool ok;

    if (isLink(fi)) {
        // Windows removes a directory link as a folder.
        ok = QFile::remove(path) || (fi.isDir() && QDir().rmdir(path));
    } else if (fi.isDir()) {
        ok = true;
        QDirIterator it(path, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);

        while (ok && it.hasNext()) {
            it.next();
            ok = removeEntry(it.fileInfo(), failed);
        }

        if (!ok) {
            return false;
        }

        ok = QDir().rmdir(path);
    } else {
        ok = QFile::remove(path);
    }

    if (!ok && failed) {
        *failed = path;
    }

    return ok;
}

bool removeProject(const ProjectRef &project, QString *failed)
{
    QFileInfo whtt(project.whtt());

    if ((whtt.exists() || whtt.isSymLink()) && !QFile::remove(whtt.absoluteFilePath())) {
        if (failed) {
            *failed = whtt.absoluteFilePath();
        }

        return false;
    }

    QFileInfo dir(project.dir());

    // A folder with no HTTrack files is not the user's mirror, so it stays.
    if (!isLink(dir) && !isProjectDir(project)) {
        return true;
    }

    return removeEntry(dir, failed);
}

QStringList addRecentProject(QStringList recent, const QString &whtt, int max)
{
    recent.removeAll(whtt);
    recent.prepend(whtt);

    while (recent.size() > max) {
        recent.removeLast();
    }

    return recent;
}
