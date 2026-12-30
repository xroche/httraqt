// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include "projectfiles.h"

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

QString ProjectRef::dir() const
{
    return baseDir + "/" + name;
}

QString ProjectRef::whtt() const
{
    return dir() + ".whtt";
}

static bool isLink(const QFileInfo &fi)
{
    return fi.isSymLink() || fi.isJunction();
}

bool isLinkFile(const QString &path)
{
    return isLink(QFileInfo(path));
}

#ifndef Q_OS_WIN
static const QFileDevice::Permissions ownerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
#endif

// NewOnly refuses a link put there after the check, and the file is never readable by others.
static bool createNew(QFile &f)
{
#ifdef Q_OS_WIN
    return f.open(QIODevice::WriteOnly | QIODevice::NewOnly);
#else
    return f.open(QIODevice::WriteOnly | QIODevice::NewOnly, ownerOnly);
#endif
}

bool writePrivateFile(const QString &path, const QByteArray &data)
{
    const QFileInfo fi(path);

    if (isLink(fi) || (fi.exists() && !fi.isFile())) {
        return false;
    }

    QFile f(path);

    if (fi.exists() && !f.remove()) {
        return false;
    }

    if (!createNew(f)) {
        return false;
    }

    if (f.write(data) != data.size() || !f.flush()) {
        f.close();
        f.remove();
        return false;
    }

    return true;
}

bool makePrivateFile(const QString &path)
{
    const QFileInfo fi(path);

    if (isLink(fi) || !fi.isFile()) {
        return false;
    }

#ifdef Q_OS_WIN
    return true;
#else
    // Only take rights away, so a read-only profile stays read-only.
    // The *User flags are the caller's access, so root would see a 0400 file as writable.
    const QFileDevice::Permissions owner = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;
    return QFile::setPermissions(path, fi.permissions() & owner);
#endif
}

bool prepareSettingsFile(const QString &path)
{
    const QFileInfo fi(path);

    if (isLink(fi)) {
        return false;
    }

    if (!fi.exists()) {
        QFile f(path);
        return createNew(f);
    }

    if (!fi.isFile()) {
        return false;
    }

    if (!makePrivateFile(path)) {
        qWarning() << "cannot make" << path << "readable by its owner only";
    }

    return true;
}

bool hasMirrorCache(const QString &dir, const QString &prefix)
{
    const QString cache = dir + "/hts-cache/" + prefix;
    return QFile::exists(cache + ".zip") || (QFile::exists(cache + ".dat") && QFile::exists(cache + ".ndx"));
}

bool resetOptionsLog(const QString &dir)
{
    const QString log = dir + "/hts-cache/doit.log";

    // The engine replays doit.log without the launch checks.
    if (!QFileInfo::exists(log) && !isLinkFile(log)) {
        return true;
    }

    return writePrivateFile(log);
}

bool engineKeepsPath(const QString &dir)
{
    if (!QDir::isAbsolutePath(dir)) {
        return false;
    }

    for (const QChar c : dir) {
        if (c == ',' || c == '"' || c.unicode() < 0x20) {
            return false;
        }

#ifndef Q_OS_WIN
        if (c == '\\') {
            return false;
        }
#endif
    }

    return !dir.endsWith('#');
}

bool markInterrupted(const QString &dir, bool resumable)
{
    const QString lock = dir + "/hts-cache/interrupted.lock";

    if (resumable) {
        return writePrivateFile(lock);
    }

    QFile::remove(lock);
    return true;
}

QString projectProfile(const QString &dir)
{
    for (const char *name : {"/hts-cache/winprofile.ini", "/linprofile.ini"}) {
        if (QFile::exists(dir + name) && !isLinkFile(dir + name)) {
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

std::optional<ProjectRef> projectOfProfile(const QString &path)
{
    const QFileInfo cache(QFileInfo(QDir::fromNativeSeparators(path)).absolutePath());

    if (path.isEmpty() || cache.fileName() != "hts-cache") {
        return std::nullopt;
    }

    const QFileInfo dir(cache.absolutePath());
    const QString name = dir.fileName();

    const QString base = QDir::cleanPath(dir.absolutePath());

    // A Windows share root such as //server/share has a name, but //server is no folder.
    if (name.isEmpty() || name == "." || name == ".." || (base.startsWith("//") && !base.mid(2).contains('/'))) {
        return std::nullopt;
    }

    return ProjectRef{dir.absolutePath(), name};
}

bool isNetworkFile(const QUrl &u)
{
    // A backslash spells a host too, the engine collapses file:///x/..//host to //host, and Windows reads \??\UNC\host.
    return u.scheme().compare("file", Qt::CaseInsensitive) == 0
           && (!u.host().isEmpty() || u.path().contains("//") || u.path().contains('\\') || u.path().contains('?'));
}

std::optional<ProjectRef> droppedProject(const QList<QUrl> &urls)
{
    if (urls.size() != 1 || isNetworkFile(urls.first())) {
        return std::nullopt;
    }

    const std::optional<ProjectRef> project = projectFromPath(urls.first().toLocalFile());

    if (project && !QFileInfo::exists(project->whtt()) && !isProjectDir(*project)) {
        return std::nullopt;
    }

    return project;
}

static bool holdsCacheFolder(const ProjectRef &project)
{
    const QFileInfo cache(project.dir() + "/hts-cache");

    // A linked hts-cache counts only with a cache in it, so Delete never takes a user folder with a stray link.
    if (cache.isDir() && isLink(cache)) {
        const QDir target(cache.absoluteFilePath());
        return QFileInfo(target.filePath("new.zip")).isFile() || QFileInfo(target.filePath("new.ndx")).isFile()
               || QFileInfo(target.filePath("winprofile.ini")).isFile();
    }

    return cache.isDir();
}

bool isProjectDir(const ProjectRef &project)
{
    const QFileInfo profile(project.dir() + "/linprofile.ini");
    return holdsCacheFolder(project) || (profile.isFile() && !isLink(profile));
}

bool deleteTakesFolder(const ProjectRef &project)
{
    return isLink(QFileInfo(project.dir())) || holdsCacheFolder(project);
}

#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
static const Qt::CaseSensitivity pathCase = Qt::CaseInsensitive;
#else
static const Qt::CaseSensitivity pathCase = Qt::CaseSensitive;
#endif

static QString realPath(const QString &path)
{
    const QString real = QFileInfo(path).canonicalFilePath();
    return real.isEmpty() ? QDir::cleanPath(QFileInfo(path).absoluteFilePath()) : real;
}

bool sameFolder(const QString &a, const QString &b)
{
    return !a.isEmpty() && !b.isEmpty() && realPath(a).compare(realPath(b), pathCase) == 0;
}

bool folderHolds(const QString &outer, const QString &inner)
{
    const QString o = realPath(outer);
    const QString i = realPath(inner);
    return !outer.isEmpty() && !inner.isEmpty() && (i.compare(o, pathCase) == 0 || i.startsWith(o + "/", pathCase));
}

// Delete takes a linked folder alone, so only the parent is resolved.
static QString parentRealPath(const QString &path)
{
    const QFileInfo fi(path);
    return QDir(realPath(fi.absolutePath())).filePath(fi.fileName());
}

bool protectedFolder(const QString &dir, const QString &baseDir)
{
    const QString real = parentRealPath(dir);
    QDir up(real);

    // A Windows share root such as //server/share counts as a root.
    if (QFileInfo(dir).fileName().isEmpty() || up.isRoot() || !up.cdUp() || up.isRoot()
        || (up.path().startsWith("//") && up.path().count('/') == 3)) {
        return true;
    }

    for (const QString &top : {QDir::homePath(), QDir::tempPath(), baseDir}) {
        // A top that is itself a link is protected under both names.
        for (const QString &inside : {realPath(top), parentRealPath(top)}) {
            if (!top.isEmpty() && (inside.compare(real, pathCase) == 0 || inside.startsWith(real + "/", pathCase))) {
                return true;
            }
        }
    }

    return false;
}

bool isHttrackTopIndex(const QString &baseDir)
{
    QFile index(baseDir + "/index.html");
    return !isLinkFile(index.fileName()) && index.open(QIODevice::ReadOnly)
           && index.read(1 << 20).contains("Mirror and index made by HTTrack");
}

bool writeProjectFile(const ProjectRef &project)
{
    if (QFileInfo::exists(project.whtt())) {
        return true;
    }

    // NewOnly refuses a dangling link, which would create its target.
    QFile f(project.whtt());
    return f.open(QIODevice::WriteOnly | QIODevice::NewOnly);
}

#ifdef Q_OS_WIN
// Without delete sharing, nobody can rename the folder or swap it for a link while it is emptied.
static HANDLE holdFolder(const QString &path)
{
    QString native = QDir::toNativeSeparators(path);
    native = native.startsWith("\\\\") ? "\\\\?\\UNC\\" + native.mid(2) : "\\\\?\\" + native;
    HANDLE h = CreateFileW(reinterpret_cast<const wchar_t *>(native.utf16()), FILE_READ_ATTRIBUTES,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    BY_HANDLE_FILE_INFORMATION info;

    if (h == INVALID_HANDLE_VALUE) {
        return h;
    }

    const DWORD attributes = GetFileInformationByHandle(h, &info) ? info.dwFileAttributes : FILE_ATTRIBUTE_REPARSE_POINT;

    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) || !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        CloseHandle(h);
        return INVALID_HANDLE_VALUE;
    }

    return h;
}

// A junction or a mounted volume is a reparse point, so it is removed and never entered.
static bool removeEntry(const QFileInfo &fi, QString *failed)
{
    const QString path = fi.absoluteFilePath();
    bool ok;

    if (isLink(fi)) {
        // Windows removes a directory link as a folder.
        ok = QFile::remove(path) || (fi.isDir() && QDir().rmdir(path));
    } else if (fi.isDir()) {
        const HANDLE held = holdFolder(path);
        ok = held != INVALID_HANDLE_VALUE;
        QDirIterator it(path, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);

        while (ok && it.hasNext()) {
            it.next();

            if (!removeEntry(it.fileInfo(), failed)) {
                CloseHandle(held);
                return false;
            }
        }

        if (held != INVALID_HANDLE_VALUE) {
            CloseHandle(held);
        }

        ok = ok && QDir().rmdir(path);
    } else {
        ok = QFile::remove(path);
    }

    if (!ok) {
        *failed = path;
    }

    return ok;
}

static bool removeTree(const QString &path, QString *failed)
{
    return removeEntry(QFileInfo(path), failed);
}
#else
void (*removeStepHook)(const QString &path, quint64 *device) = nullptr;

static bool removeAt(int dirFd, const QByteArray &name, dev_t device, const QString &path, QString *failed);

// Empties the open folder @p dirFd, never leaving the file system @p device.
static bool removeChildren(int dirFd, dev_t device, const QString &dirPath, QString *failed)
{
    // fdopendir takes the descriptor, and the names are read first because deleting while reading may skip some.
    const int listFd = dup(dirFd);
    DIR *d = listFd < 0 ? nullptr : fdopendir(listFd);

    if (d == nullptr) {
        if (listFd >= 0) {
            close(listFd);
        }

        *failed = dirPath;
        return false;
    }

    QList<QByteArray> names;
    const dirent *e;
    errno = 0;

    while ((e = readdir(d)) != nullptr) {
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) {
            names.append(QByteArray(e->d_name));
        }

        errno = 0;
    }

    const bool listed = errno == 0;
    closedir(d);

    if (!listed) {
        *failed = dirPath;
        return false;
    }

    for (const QByteArray &name : names) {
        if (!removeAt(dirFd, name, device, dirPath + "/" + QFile::decodeName(name), failed)) {
            return false;
        }
    }

    return true;
}

// Opens @p name below @p dirFd as the folder @p st describes, or fails if it became something else.
static int openSameFolder(int dirFd, const char *name, const struct stat &st)
{
    const int fd = openat(dirFd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    struct stat opened;

    if (fd >= 0 && (fstat(fd, &opened) != 0 || opened.st_dev != st.st_dev || opened.st_ino != st.st_ino)) {
        close(fd);
        return -1;
    }

    return fd;
}

static bool removeAt(int dirFd, const QByteArray &name, dev_t device, const QString &path, QString *failed)
{
    struct stat st;

    if (fstatat(dirFd, name.constData(), &st, AT_SYMLINK_NOFOLLOW) != 0) {
        if (errno == ENOENT) {
            return true;
        }

        *failed = path;
        return false;
    }

    quint64 seen = st.st_dev;

    if (removeStepHook != nullptr) {
        removeStepHook(path, &seen);
    }

    if (!S_ISDIR(st.st_mode)) {
        if (unlinkat(dirFd, name.constData(), 0) != 0) {
            *failed = path;
            return false;
        }

        return true;
    }

    // A mount point under the project is another file system, which Delete never enters.
    const int fd = seen == static_cast<quint64>(device) ? openSameFolder(dirFd, name.constData(), st) : -1;

    if (fd < 0) {
        *failed = path;
        return false;
    }

    const bool emptied = removeChildren(fd, device, path, failed);
    close(fd);

    if (!emptied) {
        return false;
    }

    if (unlinkat(dirFd, name.constData(), AT_REMOVEDIR) != 0) {
        *failed = path;
        return false;
    }

    return true;
}

// Walks by descriptor, so a folder swapped for a link during the delete fails instead of being followed.
static bool removeTree(const QString &path, QString *failed)
{
    const QFileInfo fi(path);
    const QString parent = fi.absolutePath();
    const int parentFd = open(QFile::encodeName(parent).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);

    if (parentFd < 0) {
        *failed = fi.absoluteFilePath();
        return false;
    }

    const QByteArray name = QFile::encodeName(fi.fileName());
    struct stat st;

    bool ok = fstatat(parentFd, name.constData(), &st, AT_SYMLINK_NOFOLLOW) == 0;

    if (!ok) {
        *failed = fi.absoluteFilePath();
    }

    // The project folder's own file system is the one the delete stays on.
    ok = ok && removeAt(parentFd, name, st.st_dev, fi.absoluteFilePath(), failed);
    close(parentFd);
    return ok;
}
#endif

bool removeProject(const ProjectRef &project, QString *failed)
{
    QFileInfo whtt(project.whtt());

    if ((whtt.exists() || whtt.isSymLink()) && !QFile::remove(whtt.absoluteFilePath())) {
        *failed = whtt.absoluteFilePath();
        return false;
    }

    // A folder with no hts-cache is not the user's mirror, so it stays.
    return !deleteTakesFolder(project) || removeTree(project.dir(), failed);
}

bool (*trashMover)(const QString &path) = [](const QString & path) {
    return QFile::moveToTrash(path);
};

bool trashProject(const ProjectRef &project)
{
    // The .whtt goes first, so a folder link is not removed when there is no trash.
    const QFileInfo whtt(project.whtt());

    if (isLink(whtt) ? !QFile::remove(whtt.absoluteFilePath())
        : whtt.exists() && !(whtt.isFile() && trashMover(whtt.absoluteFilePath()))) {
        return false;
    }

    // A link holds no data, and some trash implementations follow it, so it is removed.
    const QFileInfo dir(project.dir());
    QString failed;
    return isLink(dir) ? removeTree(project.dir(), &failed) : !deleteTakesFolder(project) || trashMover(project.dir());
}

void setupCommandLine(QCommandLineParser &parser)
{
    // -verbose is one unknown option, not -v -e -r ...
    parser.setSingleDashWordOptionMode(QCommandLineParser::ParseAsLongOptions);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("project", "The project file (.whtt) or folder to open.", "[project]");
}

QString projectArgument(const QStringList &args)
{
    QCommandLineParser parser;
    setupCommandLine(parser);
    parser.parse(args);
    return parser.positionalArguments().value(0);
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
