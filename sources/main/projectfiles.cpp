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

QString projectProfile(const QString &dir)
{
    for (const char *name : {"/hts-cache/winprofile.ini", "/linprofile.ini"}) {
        if (QFile::exists(dir + name)) {
            return dir + name;
        }
    }

    return QString();
}

QString cleanProjectName(const QString &typed)
{
    QString name = typed;

    for (QChar &c : name) {
        if (c == '"') {
            c = '\'';
        } else if (c.unicode() < 32) {
            c = ' ';
        } else if (QStringLiteral("~\\/:*?<>|,").contains(c)) {
            c = '_';
        }
    }

    return name;
}

QString usableProjectName(const QString &baseDir, const QString &typed)
{
    // An existing project keeps its name, which may hold characters cleaning would replace.
    if (!QDir::fromNativeSeparators(typed).contains('/') && typed != "." && typed != ".."
            && isProjectDir(ProjectRef{baseDir, typed})) {
        return typed;
    }

    QString name = cleanProjectName(typed).trimmed();

    // Windows drops trailing dots and spaces, so "a." would be "a", and ".." the parent folder.
    while (name.endsWith('.') || name.endsWith(' ')) {
        name.chop(1);
    }

    return name;
}

std::optional<ProjectRef> projectFromPath(const QString &path)
{
    if (path.isEmpty()) {
        return std::nullopt;
    }

    const QFileInfo fi(QDir(QDir::fromNativeSeparators(path)).absolutePath());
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

    // A root, a drive or a Windows share has no parent to hold a .whtt.
    if (name.isEmpty() || name == "." || name == ".." || QDir(dir).isRoot()) {
        return std::nullopt;
    }

    return ProjectRef{QFileInfo(dir).absolutePath(), name};
}

std::optional<ProjectRef> droppedProject(const QList<QUrl> &urls)
{
    if (urls.size() != 1) {
        return std::nullopt;
    }

    const std::optional<ProjectRef> project = projectFromPath(urls.first().toLocalFile());

    if (project && !QFileInfo::exists(project->whtt()) && !isProjectDir(*project)) {
        return std::nullopt;
    }

    return project;
}

static bool isLink(const QFileInfo &fi)
{
    return fi.isSymLink() || fi.isJunction();
}

bool isProjectDir(const ProjectRef &project)
{
    const QFileInfo cache(project.dir() + "/hts-cache");
    const QFileInfo profile(project.dir() + "/linprofile.ini");
    return (cache.isDir() && !isLink(cache)) || (profile.isFile() && !isLink(profile));
}

bool writeProjectFile(const ProjectRef &project)
{
    QFile f(project.whtt());

    if (f.exists()) {
        return true;
    }

    return f.open(QIODevice::WriteOnly);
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

    if (!ok) {
        *failed = path;
    }

    return ok;
}

bool removeProject(const ProjectRef &project, QString *failed)
{
    QFileInfo whtt(project.whtt());

    if ((whtt.exists() || whtt.isSymLink()) && !QFile::remove(whtt.absoluteFilePath())) {
        *failed = whtt.absoluteFilePath();
        return false;
    }

    QFileInfo dir(project.dir());

    // A folder with no HTTrack files is not the user's mirror, so it stays.
    if (!isLink(dir) && !isProjectDir(project)) {
        return true;
    }

    return removeEntry(dir, failed);
}

QString projectArgument(const QStringList &args)
{
    return args.size() > 1 ? args.at(1) : QString();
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
