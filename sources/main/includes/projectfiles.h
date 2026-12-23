// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef PROJECTFILES_H
#define PROJECTFILES_H

#include <optional>
#include <QString>
#include <QStringList>
#include <QUrl>

/// A project is the folder <baseDir>/<name>, with the file <baseDir>/<name>.whtt beside it.
struct ProjectRef {
    QString baseDir;
    QString name;

    QString dir() const;
    QString whtt() const;
};

/// Returns the project that @p path names: a .whtt file, a project folder,
/// or the winprofile.ini or linprofile.ini inside one. Only a folder path must exist.
std::optional<ProjectRef> projectFromPath(const QString &path);

/// Returns the profile the project folder @p dir uses: hts-cache/winprofile.ini, which saving writes,
/// else linprofile.ini from HTTraQt 1.4, else "" if it has neither. A profile reached through a link is skipped.
QString projectProfile(const QString &dir);

/// Returns the project named by a drop of one local .whtt file or project folder, or nothing.
std::optional<ProjectRef> droppedProject(const QList<QUrl> &urls);

/// Does @p project's folder hold a real hts-cache folder or linprofile.ini file, not a link to one?
bool isProjectDir(const ProjectRef &project);

/// Is the path @p rel inside the project folder @p dir, or a folder on the way to it, a link?
/// HTTraQt never writes through one, because a downloaded project could point it outside.
bool linkInProject(const QString &dir, const QString &rel);

/// Replaces @p rel inside the project folder @p dir with a new empty file.
/// Returns false, changing nothing, if linkInProject() is true or the file cannot be made.
bool newProjectFile(const QString &dir, const QString &rel);

/// Makes the file @p path readable by its owner only, creating it empty if missing.
/// Returns false if it cannot. Windows keeps its own access rules, so there it does nothing.
bool makePrivateFile(const QString &path);

/// Creates @p project's empty .whtt file if it is missing. Returns false if it cannot, or if it is a dangling link.
bool writeProjectFile(const ProjectRef &project);

/// Removes @p project's .whtt file, and its folder when it is a link or isProjectDir() says so.
/// A link is removed, never followed.
/// Returns false and sets @p failed to the first path that could not be removed.
bool removeProject(const ProjectRef &project, QString *failed);

/// Returns the project path in the command line @p args, the first argument after the program, or "".
QString projectArgument(const QStringList &args);

/// Returns @p recent with @p whtt moved to the front, cut to @p max entries.
QStringList addRecentProject(QStringList recent, const QString &whtt, int max);

#endif
