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
/// else linprofile.ini from HTTraQt 1.4, else "". A profile file that is a link is skipped.
QString projectProfile(const QString &dir);

/// Returns the project named by a drop of one local .whtt file or project folder, or nothing.
std::optional<ProjectRef> droppedProject(const QList<QUrl> &urls);

/// Does @p project's folder hold a real hts-cache folder or linprofile.ini file, not a link to one?
bool isProjectDir(const ProjectRef &project);

/// Is @p path itself a symbolic link or junction? A link in a parent folder does not count.
bool isLinkFile(const QString &path);

/// Writes @p data to @p path as a new file that only its owner can read on Unix. It replaces a regular file.
/// Returns false if @p path is a link or a folder, or if the write fails.
bool writePrivateFile(const QString &path, const QByteArray &data = QByteArray());

/// Makes the regular file @p path readable by its owner only on Unix. Returns false if it is a link or the change fails.
bool makePrivateFile(const QString &path);

/// Gets @p path ready for QSettings to rewrite, which keeps the file's mode.
/// A missing file is created owner-only. An existing one is made owner-only, and a failure there only warns.
/// Returns false if @p path is a link or not a regular file.
bool prepareSettingsFile(const QString &path);

/// Creates the hts-cache folder of the project folder @p dir and readies its winprofile.ini with prepareSettingsFile().
/// Returns the profile path, or nothing if it must not be saved.
std::optional<QString> readyProjectProfile(const QString &dir);

/// Makes the settings file @p path owner-only, creating it and its folder if missing. A link is left alone.
void makeConfigPrivate(const QString &path);

/// Empties hts-cache/doit.log in the project folder @p dir when a cache exists, so the engine drops the old options.
/// Returns the log path, "" when there is no cache, or nothing if the log could not be written.
std::optional<QString> resetOptionsLog(const QString &dir);

/// Creates hts-cache/interrupted.lock in the project folder @p dir if @p resumable, else removes it.
/// Returns false if the lock could not be created.
bool markInterrupted(const QString &dir, bool resumable);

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
