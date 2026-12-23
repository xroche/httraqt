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

/// Returns @p typed with '"' made "'", control characters made spaces, and ~ \ / : * ? < > | , made "_".
/// WinHTTrack replaces the same characters except ',', which the engine's -O option splits on.
QString cleanProjectName(const QString &typed);

/// Returns the name Next uses: @p typed itself if it is a project folder in @p baseDir,
/// else @p typed cleaned and trimmed, or "" if nothing is left.
QString usableProjectName(const QString &baseDir, const QString &typed);

/// Returns the project that @p path names: a .whtt file, a project folder,
/// or the winprofile.ini or linprofile.ini inside one. Only a folder path must exist.
std::optional<ProjectRef> projectFromPath(const QString &path);

/// Returns the profile the project folder @p dir uses: hts-cache/winprofile.ini, which saving writes,
/// else linprofile.ini from HTTraQt 1.4, else "" if it has neither.
QString projectProfile(const QString &dir);

/// Returns the project named by a drop of one local .whtt file or project folder, or nothing.
std::optional<ProjectRef> droppedProject(const QList<QUrl> &urls);

/// Does @p project's folder hold a real hts-cache folder or linprofile.ini file, not a link to one?
bool isProjectDir(const ProjectRef &project);

/// Creates @p project's empty .whtt file if it is missing. Returns false if it cannot.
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
