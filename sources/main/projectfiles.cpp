// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include "projectfiles.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
// ntstatus.h defines the STATUS_* codes that windows.h would also define.
#define WIN32_NO_STATUS
#include <windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <winternl.h>
#include <aclapi.h>
#include <fcntl.h>
#include <io.h>
#include <sddl.h>
#include <cstring>
#include <string>
#include <vector>
#else
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

#ifdef Q_OS_WIN
namespace {
// This DACL inherits nothing and admits only the user, SYSTEM and Administrators.
class OwnerOnlyDescriptor
{
public:
    explicit OwnerOnlyDescriptor(const QString &inherit = QString())
    {
        HANDLE token = nullptr;

        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
            return;
        }

        DWORD size = 0;
        GetTokenInformation(token, TokenUser, nullptr, 0, &size);
        QByteArray buf(int(size), 0);
        LPWSTR sid = nullptr;

        if (size > 0 && GetTokenInformation(token, TokenUser, buf.data(), size, &size)
                && ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(buf.data())->User.Sid, &sid)) {
            const QString ace = "(A;" + inherit + ";FA;;;";
            const QString sddl = "D:P" + ace + "SY)" + ace + "BA)" + ace + QString::fromWCharArray(sid) + ")";
            LocalFree(sid);

            if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(reinterpret_cast<LPCWSTR>(sddl.utf16()), SDDL_REVISION_1,
                    &sd, nullptr)) {
                sd = nullptr;
            }
        }

        CloseHandle(token);
    }
    ~OwnerOnlyDescriptor()
    {
        LocalFree(sd);
    }
    OwnerOnlyDescriptor(const OwnerOnlyDescriptor &) = delete;
    OwnerOnlyDescriptor &operator=(const OwnerOnlyDescriptor &) = delete;

    PSECURITY_DESCRIPTOR sd = nullptr;
};
}

// A plain path stops at 260 characters.
static std::wstring longPath(const QString &path)
{
    QString abs = QDir::toNativeSeparators(QDir::cleanPath(QFileInfo(path).absoluteFilePath()));

    if (abs.startsWith(QLatin1String("\\\\?\\"))) {
        return abs.toStdWString();
    }

    if (abs.startsWith(QLatin1String("\\\\"))) {
        abs.replace(0, 2, QLatin1String("\\\\?\\UNC\\"));
    } else {
        abs.prepend(QLatin1String("\\\\?\\"));
    }

    return abs.toStdWString();
}

static HANDLE openForAcl(const QString &path, DWORD flags)
{
    return CreateFileW(longPath(path).c_str(), READ_CONTROL | WRITE_DAC, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | flags, nullptr);
}

// A FAT or exFAT volume keeps no ACL, so there is nothing to change.
static bool setOwnerOnly(HANDLE h, const QString &inherit)
{
    DWORD volume = 0;

    if (GetVolumeInformationByHandleW(h, nullptr, 0, nullptr, nullptr, &volume, nullptr, 0) && !(volume & FILE_PERSISTENT_ACLS)) {
        return true;
    }

    const OwnerOnlyDescriptor owner(inherit);
    PACL dacl = nullptr;
    BOOL present = FALSE;
    BOOL defaulted = FALSE;
    return owner.sd && GetSecurityDescriptorDacl(owner.sd, &present, &dacl, &defaulted) && present
           && SetSecurityInfo(h, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr,
                              dacl, nullptr) == ERROR_SUCCESS;
}
#else
static const QFileDevice::Permissions ownerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;
#endif

// NewOnly refuses a link put there after the check, and the file is never readable by others.
static bool createNew(QFile &f)
{
#ifdef Q_OS_WIN
    // The file gets its ACL as it is created, so no other user can open it before it is written.
    const OwnerOnlyDescriptor owner;

    if (!owner.sd) {
        return false;
    }

    SECURITY_ATTRIBUTES sa = {DWORD(sizeof(sa)), owner.sd, FALSE};
    const HANDLE h = CreateFileW(longPath(f.fileName()).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_NEW,
                                 FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);

    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }

    const int fd = _open_osfhandle(intptr_t(h), _O_WRONLY | _O_BINARY);

    if (fd < 0) {
        CloseHandle(h);
        return false;
    }

    if (!f.open(fd, QIODevice::WriteOnly, QFileDevice::AutoCloseHandle)) {
        _close(fd);
        return false;
    }

    return true;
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
        QFile::remove(path);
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
    // The handle does not follow a link put there after the check.
    const HANDLE h = openForAcl(path, 0);

    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }

    BY_HANDLE_FILE_INFORMATION info = {};
    // A hard link shares its ACL with the other name, which may sit anywhere.
    const bool ok = GetFileInformationByHandle(h, &info) && info.nNumberOfLinks == 1
                    && !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) && setOwnerOnly(h, QString());
    CloseHandle(h);

    if (!ok) {
        qWarning() << "cannot make" << path << "readable by its owner only";
    }

    return ok;
#else
    // Only take rights away, so a read-only profile stays read-only.
    // The *User flags are the caller's access, so root would see a 0400 file as writable.
    const QFileDevice::Permissions owner = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;

    // chmod fails on a FAT volume, which has no rights to take away.
    if (!QFile::setPermissions(path, fi.permissions() & owner)) {
        qWarning() << "cannot make" << path << "readable by its owner only";
    }

    return true;
#endif
}

bool makePrivateFolder(const QString &dir)
{
#ifdef Q_OS_WIN
    const HANDLE h = openForAcl(dir, FILE_FLAG_BACKUP_SEMANTICS);

    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }

    BY_HANDLE_FILE_INFORMATION info = {};
    bool ok = GetFileInformationByHandle(h, &info) && (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);

    // A linked hts-cache keeps the ACL of the place it points to.
    if (ok && !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
        ok = setOwnerOnly(h, QStringLiteral("OICI"));
    }

    CloseHandle(h);
    return ok;
#else
    return QFileInfo(dir).isDir();
#endif
}

bool prepareSettingsFile(const QString &path)
{
    const QFileInfo fi(path);

    if (isLink(fi)) {
        return false;
    }

    // QSettings writes a new file beside it, and the engine adds its own files to hts-cache.
    if (QFileInfo(fi.absolutePath()).fileName() == QLatin1String("hts-cache") && !makePrivateFolder(fi.absolutePath())) {
        return false;
    }

    if (!fi.exists()) {
        QFile f(path);
        return createNew(f);
    }

    if (!fi.isFile()) {
        return false;
    }

    return makePrivateFile(path);
}

bool syncPrivateSettings(QSettings &s)
{
    s.sync();

    return s.status() == QSettings::NoError && (!QFileInfo::exists(s.fileName()) || makePrivateFile(s.fileName()));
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

    std::optional<ProjectRef> project = projectFromPath(urls.first().toLocalFile());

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

void (*removeStepHook)(const QString &path) = nullptr;
bool (*mountIdHook)(const QString &path, MountId *mount) = nullptr;

// A deeper folder stops the delete, so a hostile tree cannot use up handles or the stack.
static const int maxRemoveDepth = 256;

bool isPlainEntryName(const QString &name)
{
    return !name.isEmpty() && name != "." && name != ".." && !name.contains('\\') && !name.contains('/') && !name.contains(':');
}

static bool failAt(const QString &path, QString *failed)
{
    *failed = path;
    return false;
}

#ifdef Q_OS_WIN
using Folder = HANDLE;

static bool mountOf(HANDLE h, MountId *mount)
{
    BY_HANDLE_FILE_INFORMATION info;

    if (!GetFileInformationByHandle(h, &info)) {
        return false;
    }

    *mount = info.dwVolumeSerialNumber;
    return true;
}
#else
using Folder = int;
// These descriptors only anchor *at calls, so a folder needs no read right to be opened.
#if defined(O_PATH)
static const int folderFlags = O_PATH | O_DIRECTORY | O_CLOEXEC;
#elif defined(O_SEARCH)
static const int folderFlags = O_SEARCH | O_DIRECTORY | O_CLOEXEC;
#else
static const int folderFlags = O_RDONLY | O_DIRECTORY | O_CLOEXEC;
#endif

// Reads the mount of the open folder @p fd. A bind mount keeps st_dev, so Linux needs the mount id.
static bool mountOf(int fd, MountId *mount)
{
#ifdef Q_OS_LINUX
#if defined(STATX_MNT_ID) && !defined(HTTRAQT_NO_STATX_MNT_ID)
    struct statx stx;

    if (statx(fd, "", AT_EMPTY_PATH | AT_SYMLINK_NOFOLLOW, STATX_MNT_ID, &stx) == 0 && (stx.stx_mask & STATX_MNT_ID)) {
        *mount = stx.stx_mnt_id;
        return true;
    }

#endif
    // Unlike name_to_handle_at, fdinfo shows the mount id on every file system, overlayfs included.
    char path[48];
    snprintf(path, sizeof(path), "/proc/self/fdinfo/%d", fd);
    const int info = open(path, O_RDONLY | O_CLOEXEC);

    if (info < 0) {
        return false;
    }

    char text[4096];
    size_t size = 0;
    ssize_t got;

    while (size < sizeof(text) - 1 && (got = read(info, text + size, sizeof(text) - 1 - size)) > 0) {
        size += static_cast<size_t>(got);
    }

    close(info);
    text[size] = '\0';
    const char *line = strstr(text, "\nmnt_id:");

    if (line == nullptr) {
        return false;
    }

    const char *value = line + 8;
    char *end;
    errno = 0;
    const unsigned long long id = strtoull(value, &end, 10);

    if (end == value || errno != 0) {
        return false;
    }

    *mount = static_cast<MountId>(id);
    return true;
#else
    struct stat st;

    if (fstat(fd, &st) != 0) {
        return false;
    }

    *mount = static_cast<MountId>(st.st_dev);
    return true;
#endif
}
#endif

// Delete never leaves the project folder's file system, so it reads the mount of each folder it opens.
static bool enterFolder(Folder fd, MountId *rootMount, const QString &path, int depth)
{
    MountId mount;

    if (!mountOf(fd, &mount) || (mountIdHook != nullptr && !mountIdHook(path, &mount))) {
        return false;
    }

    if (depth == 0) {
        *rootMount = mount;
    }

    return mount == *rootMount;
}

#ifdef Q_OS_WIN
// Opens @p name below @p dir, or the link itself when it is one, so no step resolves a full path.
static HANDLE openAt(HANDLE dir, const QString &name, ACCESS_MASK access)
{
    using NtCreateFileFn = decltype(&NtCreateFile);
    static const auto ntCreateFile = reinterpret_cast<NtCreateFileFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtCreateFile"));

    if (ntCreateFile == nullptr || name.isEmpty() || name.size() > 0x7fff) {
        SetLastError(ERROR_INVALID_NAME);
        return INVALID_HANDLE_VALUE;
    }

    UNICODE_STRING uname;
    uname.Buffer = const_cast<PWSTR>(reinterpret_cast<const wchar_t *>(name.utf16()));
    uname.Length = uname.MaximumLength = static_cast<USHORT>(name.size() * sizeof(wchar_t));
    OBJECT_ATTRIBUTES attributes = {};
    attributes.Length = sizeof(attributes);
    attributes.RootDirectory = dir;
    attributes.ObjectName = &uname;
    attributes.Attributes = OBJ_CASE_INSENSITIVE;
    IO_STATUS_BLOCK io = {};
    HANDLE h = INVALID_HANDLE_VALUE;
    const NTSTATUS status = ntCreateFile(&h, access | SYNCHRONIZE, &attributes, &io, nullptr, 0,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, FILE_OPEN,
                                         FILE_OPEN_REPARSE_POINT | FILE_SYNCHRONOUS_IO_NONALERT, nullptr, 0);

    if (status >= 0) {
        return h;
    }

    // Another process removed it first.
    SetLastError(status == STATUS_OBJECT_NAME_NOT_FOUND || status == STATUS_OBJECT_PATH_NOT_FOUND || status == STATUS_DELETE_PENDING
                 ? ERROR_FILE_NOT_FOUND : ERROR_ACCESS_DENIED);
    return INVALID_HANDLE_VALUE;
}

// An all-zero or all-ones id is unknown, and matches any.
static bool knownId(const FILE_ID_128 &id)
{
    static const FILE_ID_128 zero = {};
    FILE_ID_128 ones;
    memset(&ones, 0xff, sizeof(ones));
    return memcmp(&id, &zero, sizeof(id)) != 0 && memcmp(&id, &ones, sizeof(id)) != 0;
}

// A 64-bit id is the low half of the 128-bit one.
static FILE_ID_128 wideId(LONGLONG id)
{
    FILE_ID_128 wide = {};

    if (id != FILE_INVALID_FILE_ID) {
        memcpy(wide.Identifier, &id, sizeof(id));
    }

    return wide;
}

struct ListedEntry {
    QString name;
    FILE_ID_128 id;
};

static FILE_ID_128 listedId(const FILE_ID_EXTD_DIR_INFO &e)
{
    return e.FileId;
}

static FILE_ID_128 listedId(const FILE_ID_BOTH_DIR_INFO &e)
{
    return wideId(e.FileId.QuadPart);
}

static FILE_ID_128 listedId(const FILE_FULL_DIR_INFO &)
{
    return wideId(0);
}

template <typename Info>
static bool listWith(HANDLE dir, FILE_INFO_BY_HANDLE_CLASS restart, FILE_INFO_BY_HANDLE_CLASS next, std::vector<ListedEntry> *entries)
{
    std::vector<quint64> buffer(8192);
    FILE_INFO_BY_HANDLE_CLASS query = restart;
    entries->clear();

    while (GetFileInformationByHandleEx(dir, query, buffer.data(), static_cast<DWORD>(buffer.size() * sizeof(quint64)))) {
        query = next;
        const char *at = reinterpret_cast<const char *>(buffer.data());

        for (;;) {
            const auto *e = reinterpret_cast<const Info *>(at);
            const QString name = QString::fromWCharArray(e->FileName, static_cast<int>(e->FileNameLength / sizeof(WCHAR)));

            if (name != "." && name != "..") {
                entries->push_back({name, listedId(*e)});
            }

            if (e->NextEntryOffset == 0) {
                break;
            }

            at += e->NextEntryOffset;
        }
    }

    return GetLastError() == ERROR_NO_MORE_FILES || GetLastError() == ERROR_FILE_NOT_FOUND;
}

// ReFS needs the 128-bit ids, and a file system that rejects both id listings gives no id.
static bool listFolder(HANDLE dir, std::vector<ListedEntry> *entries)
{
    return listWith<FILE_ID_EXTD_DIR_INFO>(dir, FileIdExtdDirectoryRestartInfo, FileIdExtdDirectoryInfo, entries)
           || listWith<FILE_ID_BOTH_DIR_INFO>(dir, FileIdBothDirectoryRestartInfo, FileIdBothDirectoryInfo, entries)
           || listWith<FILE_FULL_DIR_INFO>(dir, FileFullDirectoryRestartInfo, FileFullDirectoryInfo, entries);
}

// Is the open folder @p h still the one listed with @p id?
static bool isListedFolder(HANDLE h, const FILE_ID_128 &id)
{
    FILE_ID_INFO wide;
    BY_HANDLE_FILE_INFORMATION info;
    FILE_ID_128 opened;

    if (GetFileInformationByHandleEx(h, FileIdInfo, &wide, sizeof(wide))) {
        opened = wide.FileId;
    } else if (GetFileInformationByHandle(h, &info)) {
        opened = wideId(static_cast<LONGLONG>((static_cast<quint64>(info.nFileIndexHigh) << 32) | info.nFileIndexLow));
    } else {
        return false;
    }

    return !knownId(id) || !knownId(opened) || memcmp(&id, &opened, sizeof(id)) == 0;
}

static bool dispose(HANDLE h)
{
    FILE_DISPOSITION_INFO_EX posix = {FILE_DISPOSITION_FLAG_DELETE | FILE_DISPOSITION_FLAG_POSIX_SEMANTICS
                                      | FILE_DISPOSITION_FLAG_IGNORE_READONLY_ATTRIBUTE
                                     };

    if (SetFileInformationByHandle(h, FileDispositionInfoEx, &posix, sizeof(posix))) {
        return true;
    }

    // Older Windows and FAT know only the plain disposition.
    FILE_DISPOSITION_INFO plain = {TRUE};
    return SetFileInformationByHandle(h, FileDispositionInfo, &plain, sizeof(plain)) != 0;
}

static bool removeAt(HANDLE dir, const ListedEntry &entry, MountId rootMount, const QString &path, QString *failed, int depth);

static bool removeChildren(HANDLE dir, MountId rootMount, const QString &dirPath, QString *failed, int depth)
{
    std::vector<ListedEntry> entries;

    if (!listFolder(dir, &entries)) {
        return failAt(dirPath, failed);
    }

    for (const ListedEntry &entry : entries) {
        if (!removeAt(dir, entry, rootMount, dirPath + "/" + entry.name, failed, depth)) {
            return false;
        }
    }

    return true;
}

// Removes a link or file as is, and a folder only if it is still the listed one (id 0 matches any).
static bool removeAt(HANDLE dir, const ListedEntry &entry, MountId rootMount, const QString &path, QString *failed, int depth)
{
    if (removeStepHook != nullptr) {
        removeStepHook(path);
    }

    // A hostile file server may list a name that reaches another folder or a stream.
    if (!isPlainEntryName(entry.name)) {
        return failAt(path, failed);
    }

    HANDLE h = openAt(dir, entry.name, DELETE | FILE_READ_ATTRIBUTES | FILE_LIST_DIRECTORY | FILE_TRAVERSE);
    const bool listable = h != INVALID_HANDLE_VALUE;

    // An empty folder the user cannot list still goes, as rmdir does on Unix.
    if (!listable && GetLastError() != ERROR_FILE_NOT_FOUND) {
        h = openAt(dir, entry.name, DELETE | FILE_READ_ATTRIBUTES);
    }

    if (h == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_NOT_FOUND || failAt(path, failed);
    }

    FILE_ATTRIBUTE_TAG_INFO tag = {};
    bool ok = GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof(tag)) != 0;
    // A cloud placeholder folder (OneDrive) has a tag too, but holds its own files.
    const bool link = (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && IsReparseTagNameSurrogate(tag.ReparseTag);

    if (ok && listable && (tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !link) {
        if (!isListedFolder(h, entry.id) || depth >= maxRemoveDepth || !enterFolder(h, &rootMount, path, depth)) {
            CloseHandle(h);
            return failAt(path, failed);
        }

        if (!removeChildren(h, rootMount, path, failed, depth + 1)) {
            CloseHandle(h);
            return false;
        }
    }

    ok = ok && dispose(h);
    CloseHandle(h);
    return ok || failAt(path, failed);
}

// Walks by handle, so a folder swapped for a junction during the delete is removed as a link, never followed.
static bool removeTree(const QString &path, QString *failed)
{
    const QFileInfo fi(path);
    // Known limit: a parent folder swapped before the delete starts is followed.
    // Known limit: a Samba server-side symlink looks like a folder, so it is walked.
    const HANDLE parent = CreateFileW(longPath(fi.absolutePath()).c_str(), FILE_TRAVERSE | SYNCHRONIZE,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                      FILE_FLAG_BACKUP_SEMANTICS, nullptr);

    if (parent == INVALID_HANDLE_VALUE) {
        return failAt(fi.absoluteFilePath(), failed);
    }

    const bool ok = removeAt(parent, {fi.fileName(), wideId(0)}, 0, fi.absoluteFilePath(), failed, 0);
    CloseHandle(parent);
    return ok;
}
#else
// Opens @p name below @p dirFd as the folder @p st describes, or fails if it became something else.
static int openSameFolder(int dirFd, const char *name, const struct stat &st)
{
    const int fd = openat(dirFd, name, folderFlags | O_NOFOLLOW);
    struct stat opened;

    if (fd < 0 || (fstat(fd, &opened) == 0 && opened.st_dev == st.st_dev && opened.st_ino == st.st_ino)) {
        return fd;
    }

    close(fd);
    errno = ESTALE;
    return -1;
}

static bool removeAt(int dirFd, const QByteArray &name, MountId rootMount, const QString &path, QString *failed, int depth);

// A name listed by path but gone from @p dirFd is skipped, and a name missed makes the final rmdir fail.
static bool removeChildren(int dirFd, MountId rootMount, const QString &dirPath, QString *failed, int depth)
{
    const QStringList names = QDir(dirPath).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);

    for (const QString &name : names) {
        if (!removeAt(dirFd, QFile::encodeName(name), rootMount, dirPath + "/" + name, failed, depth)) {
            return false;
        }
    }

    return true;
}

static bool removeAt(int dirFd, const QByteArray &name, MountId rootMount, const QString &path, QString *failed, int depth)
{
    struct stat st;

    if (fstatat(dirFd, name.constData(), &st, AT_SYMLINK_NOFOLLOW) != 0) {
        // Another process removed it first.
        return errno == ENOENT || failAt(path, failed);
    }

    if (removeStepHook != nullptr) {
        removeStepHook(path);
    }

    if (!S_ISDIR(st.st_mode)) {
        return unlinkat(dirFd, name.constData(), 0) == 0 || failAt(path, failed);
    }

    if (depth >= maxRemoveDepth) {
        return failAt(path, failed);
    }

    // A subfolder moved out of the tree after it was opened is still emptied.
    const int fd = openSameFolder(dirFd, name.constData(), st);

    // An unreadable empty folder still goes, because rmdir needs no right on the folder itself.
    if (fd < 0 && errno != EACCES) {
        return failAt(path, failed);
    }

    if (fd >= 0) {
        if (!enterFolder(fd, &rootMount, path, depth)) {
            close(fd);
            return failAt(path, failed);
        }

        const bool emptied = removeChildren(fd, rootMount, path, failed, depth + 1);
        close(fd);

        if (!emptied) {
            return false;
        }
    }

    return unlinkat(dirFd, name.constData(), AT_REMOVEDIR) == 0 || failAt(path, failed);
}

// Walks by descriptor, so a folder swapped for a link during the delete fails instead of being followed.
static bool removeTree(const QString &path, QString *failed)
{
    const QFileInfo fi(path);
    const int parentFd = open(QFile::encodeName(fi.absolutePath()).constData(), folderFlags);

    if (parentFd < 0) {
        return failAt(fi.absoluteFilePath(), failed);
    }

    const bool ok = removeAt(parentFd, QFile::encodeName(fi.fileName()), 0, fi.absoluteFilePath(), failed, 0);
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

bool (*projectRemover)(const ProjectRef &project, QString *failed) = removeProject;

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
