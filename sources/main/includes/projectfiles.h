// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef PROJECTFILES_H
#define PROJECTFILES_H

#include <optional>
#include <QString>
#include <QStringList>
#include <QUrl>

class QSettings;

class QCommandLineParser;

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

/// Returns the project whose hts-cache folder holds the options file @p path, or nothing.
std::optional<ProjectRef> projectOfProfile(const QString &path);

/// Returns the profile the project folder @p dir uses: hts-cache/winprofile.ini, which saving writes,
/// else linprofile.ini from HTTraQt 1.4, else "". A profile file that is a link is skipped.
QString projectProfile(const QString &dir);

/// Returns the project named by a drop of one local .whtt file or project folder, or nothing.
std::optional<ProjectRef> droppedProject(const QList<QUrl> &urls);

/// Does @p url name a file on another host? Windows opens one with the user's login, even to read its type,
/// so a caller must not touch it.
bool isNetworkFile(const QUrl &url);

/// Does @p project's folder hold an hts-cache folder (if a link, one with a cache in it), or a linprofile.ini file that is not a link?
bool isProjectDir(const ProjectRef &project);

/// Is @p path itself a symbolic link or junction? A link in a parent folder does not count.
bool isLinkFile(const QString &path);

/// Writes @p data to @p path as a new file that only its owner can read. It replaces a regular file.
/// On Windows, the file gets an ACL with no inherited entry that lets in the user, SYSTEM and Administrators only.
/// Returns false if @p path is a link or a folder, or if the write fails.
bool writePrivateFile(const QString &path, const QByteArray &data = QByteArray());

/// Gives the regular file @p path the rights of writePrivateFile. Returns false if it is a link, or on Windows a hard link or an ACL
/// that cannot change. A volume with no rights to change, such as FAT, counts as done.
bool makePrivateFile(const QString &path);

/// Makes the folder @p dir owner-only on Windows, for the files created in it too. A linked folder keeps its ACL.
/// Returns false if @p dir is not a folder or its ACL cannot change. Unix leaves the mode alone.
bool makePrivateFolder(const QString &dir);

/// Gets @p path ready for QSettings, which keeps the mode of the file it rewrites.
/// A missing file is created owner-only, and an existing one goes through makePrivateFile. A folder named hts-cache goes through
/// makePrivateFolder. Returns false if @p path is a link, not a regular file, or one of these fails.
bool prepareSettingsFile(const QString &path);

/// Saves @p s, whose file prepareSettingsFile readied, then passes the new file to makePrivateFile. Returns false if either fails.
bool syncPrivateSettings(QSettings &s);

/// Does the project folder @p dir hold a @p prefix cache: hts-cache/<prefix>.zip, or <prefix>.dat with <prefix>.ndx?
bool hasMirrorCache(const QString &dir, const QString &prefix = "new");

/// Empties hts-cache/doit.log in the project folder @p dir when it exists or is a link.
/// Returns false if the log could not be written.
bool resetOptionsLog(const QString &dir);

/// Would the engine use @p dir unchanged as its -O folder? A relative path is refused. The engine splits a path at a
/// comma, drops quotes and control characters, reads a backslash as a slash outside Windows, and expands a trailing #.
bool engineKeepsPath(const QString &dir);

/// Creates hts-cache/interrupted.lock in the project folder @p dir if @p resumable, else removes it.
/// Returns false if the lock could not be created.
bool markInterrupted(const QString &dir, bool resumable);

/// Creates @p project's empty .whtt file if it is missing. Returns false if it cannot.
bool writeProjectFile(const ProjectRef &project);

/// Does Delete take @p project's folder? Only a link, or a folder with an hts-cache as isProjectDir() counts it.
bool deleteTakesFolder(const ProjectRef &project);

/// Must Delete refuse to take the folder @p dir, because it holds more than one mirror?
/// Returns true for a root, a folder just below one, and a folder that is or holds the home, the temporary folder
/// or @p baseDir, through links too. An empty @p baseDir is skipped.
bool protectedFolder(const QString &dir, const QString &baseDir);

/// Is @p inner the folder @p outer, or inside it, through links too? An empty path is in none.
bool folderHolds(const QString &outer, const QString &inner);

/// Did HTTrack write @p baseDir's index.html, which a top index rebuild overwrites?
bool isHttrackTopIndex(const QString &baseDir);

/// Do @p a and @p b name one folder, through links too? An empty path names none.
bool sameFolder(const QString &a, const QString &b);

/// Moves @p project's .whtt file, then its folder when deleteTakesFolder() says so, to the trash. A link is removed instead.
/// Returns false if one of them could not go. The .whtt may then be gone already.
bool trashProject(const ProjectRef &project);

/// Moves @p path to the trash and says if it went. Tests replace it to act as a system with no trash.
extern bool (*trashMover)(const QString &path);

/// Removes @p project's .whtt file, and its folder when deleteTakesFolder() says so.
/// A link is removed, never followed.
/// Returns false and sets @p failed to the first path that could not be removed.
bool removeProject(const ProjectRef &project, QString *failed);

/// Calls removeProject(). Tests replace it to watch the delete.
extern bool (*projectRemover)(const ProjectRef &project, QString *failed);

/// Can the delete open @p name, as a folder listing gave it, as one entry of that folder?
/// False for "", ".", ".." and any name with \, / or :, which a hostile file server may list.
bool isPlainEntryName(const QString &name);

/// MountId names the file system of an entry: the Linux mount id, the volume serial on Windows, else st_dev.
using MountId = quint64;

/// Tests set this seam. It gets each entry's path after it is listed and before it is opened or removed.
extern void (*removeStepHook)(const QString &path);

/// Tests set this seam. It gets each opened folder's path and may change the @p mount read from it.
/// Returning false acts as if the mount could not be read.
extern bool (*mountIdHook)(const QString &path, MountId *mount);

/// Declares --help, --version and the optional project path on @p parser.
void setupCommandLine(QCommandLineParser &parser);

/// Returns the project path in the command line @p args, the first argument that is not an option, or "".
QString projectArgument(const QStringList &args);

/// Returns @p recent with @p whtt moved to the front, cut to @p max entries.
QStringList addRecentProject(QStringList recent, const QString &whtt, int max);

#endif
