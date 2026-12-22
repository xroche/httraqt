// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef PROJECTFILES_H
#define PROJECTFILES_H

#include <optional>
#include <QString>
#include <QStringList>

/// A project is the folder <baseDir>/<name>, with the file <baseDir>/<name>.whtt beside it.
struct ProjectRef {
    QString baseDir;
    QString name;

    QString dir() const;
    QString whtt() const;
};

/// Returns the project that @p path names: a .whtt file, a project folder,
/// or the winprofile.ini or linprofile.ini inside one. Nothing need exist.
std::optional<ProjectRef> projectFromPath(const QString &path);

/// Does @p project's folder hold HTTrack settings or a cache?
bool isProjectDir(const ProjectRef &project);

/// Creates @p project's empty .whtt file if it is missing. Returns false if it cannot.
bool writeProjectFile(const ProjectRef &project);

/// Removes @p project's .whtt file, and its folder when isProjectDir() says so. A link inside
/// the folder, or the folder itself when it is a link, is removed without touching its target.
/// Returns false and sets @p failed to the first path that could not be removed.
bool removeProject(const ProjectRef &project, QString *failed);

/// Returns @p recent with @p whtt moved to the front, cut to @p max entries.
QStringList addRecentProject(QStringList recent, const QString &whtt, int max);

#endif
