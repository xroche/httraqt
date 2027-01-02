// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#ifdef Q_OS_WIN
#include <QProcess>
#include <winsock2.h>
#include <windows.h>
#include <winioctl.h>
#include <winternl.h>
#endif
#include <QStandardPaths>
#include <QTemporaryDir>
#include "projectfiles.h"
#include "testacl.h"
#include "testperms.h"
#include "check.h"

#ifdef Q_OS_LINUX
#include <sched.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

static bool touch(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly);
}

// The owner, group and other bits only: the *User flags vary with who runs the test.
static QFileDevice::Permissions ownerMode(const QString &path)
{
    const QFileDevice::Permissions all = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
                                         | QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                         | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    return QFileInfo(path).permissions() & all;
}

static bool refersTo(const std::optional<ProjectRef> &p, const QString &base, const QString &name)
{
    return p && p->baseDir == base && p->name == name;
}

static QString swapAt;
static QString swapTo;
static bool swapped = false;

// Windows may refuse to move a folder while the delete holds it open, so the ancestor race may not swap.
static bool moveRefused = false;

// A race that never swapped proves nothing, so the log says which ones did.
static void logSwap(const char *race)
{
    std::printf("projectfiles: %s race swapped=%d refused=%d\n", race, swapped, moveRefused);
}

#ifndef Q_OS_WIN
static void swapForLink(const QString &path)
{
    if (path == swapAt && !swapped) {
        swapped = QDir(path).removeRecursively() && QFile::link(swapTo, path);
    }
}

// Swaps swapAt for a link once its content is being removed.
static void swapAncestor(const QString &path)
{
    if (path == swapAt + "/x" && !swapped) {
        swapped = QDir().rename(swapAt, swapAt + ".away") && QFile::link(swapTo, swapAt);
    }
}

// Moves swapAt away and leaves a link to it, so only the link's own inode differs.
static void swapForSelfLink(const QString &path)
{
    if (path == swapAt && !swapped) {
        swapped = QDir().rename(path, path + ".away") && QFile::link(path + ".away", path);
    }
}
#else
static bool moveFolder(const QString &from, const QString &to)
{
    if (QDir().rename(from, to)) {
        return true;
    }

    moveRefused = GetLastError() == ERROR_ACCESS_DENIED;
    std::fprintf(stderr, "projectfiles: Windows refused to move %s, error %lu\n", qPrintable(from), GetLastError());
    return false;
}

// mklink /J needs no administrator right, unlike a symbolic link.
static bool junction(const QString &link, const QString &target)
{
    return QProcess::execute("cmd", {"/c", "mklink", "/J", QDir::toNativeSeparators(link), QDir::toNativeSeparators(target)}) == 0
           && QFileInfo(link).isJunction();
}

static bool folderSymlink(const QString &link, const QString &target)
{
    return CreateSymbolicLinkW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(link).utf16()),
                               reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(target).utf16()),
                               SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)
           && QFileInfo(link).isSymLink();
}

// Gives the empty folder @p dir a tag that is no link, as OneDrive does, then creates @p name in it through its handle.
static bool taggedFolder(const QString &dir, const QString &name)
{
    using NtCreateFileFn = decltype(&NtCreateFile);
    const auto ntCreateFile = reinterpret_cast<NtCreateFileFn>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtCreateFile"));
    const HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(dir).utf16()), GENERIC_READ | GENERIC_WRITE,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);

    if (ntCreateFile == nullptr || h == INVALID_HANDLE_VALUE) {
        return false;
    }

    REPARSE_GUID_DATA_BUFFER tag = {};
    // A third-party tag, with neither the Microsoft nor the name-surrogate bit.
    tag.ReparseTag = 0x0000abcd;
    tag.ReparseGuid = {0x6e0c1b6f, 0x2f4d, 0x4c4b, {0x9a, 0x1e, 0x51, 0x7a, 0x20, 0x6d, 0x3c, 0x11}};
    DWORD size = 0;
    bool ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &tag, REPARSE_GUID_DATA_BUFFER_HEADER_SIZE, nullptr, 0, &size, nullptr) != 0;
    UNICODE_STRING uname;
    uname.Buffer = const_cast<PWSTR>(reinterpret_cast<const wchar_t *>(name.utf16()));
    uname.Length = uname.MaximumLength = static_cast<USHORT>(name.size() * sizeof(wchar_t));
    OBJECT_ATTRIBUTES attributes = {};
    attributes.Length = sizeof(attributes);
    attributes.RootDirectory = h;
    attributes.ObjectName = &uname;
    IO_STATUS_BLOCK io = {};
    HANDLE file = INVALID_HANDLE_VALUE;
    ok = ok && ntCreateFile(&file, GENERIC_WRITE | SYNCHRONIZE, &attributes, &io, nullptr, FILE_ATTRIBUTE_NORMAL,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, FILE_CREATE,
                            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT, nullptr, 0) >= 0;

    if (ok) {
        CloseHandle(file);
    }

    CloseHandle(h);
    return ok;
}

static void swapForJunction(const QString &path)
{
    if (path == swapAt && !swapped) {
        swapped = QDir(path).removeRecursively() && junction(path, swapTo);
    }
}

// Swaps swapAt for a junction once its content is being removed.
static void swapAncestorJunction(const QString &path)
{
    if (path == swapAt + "/x" && !swapped) {
        swapped = moveFolder(swapAt, swapAt + ".away") && junction(swapAt, swapTo);
    }
}
#endif

// Puts another folder where swapAt was. Windows may refuse the rename, so there it is a new folder with a new file id.
static void swapForFolder(const QString &path)
{
    if (path == swapAt && !swapped) {
#ifdef Q_OS_WIN
        swapped = QDir(path).removeRecursively() && QDir().mkdir(path) && touch(path + "/keep.txt");
#else
        swapped = QDir().rename(path, path + ".away") && QDir().rename(swapTo, path);
#endif
    }
}

// Whichever of swapAt and swapTo comes first removes the other.
static void removeSibling(const QString &path)
{
    if ((path == swapAt || path == swapTo) && !swapped) {
        swapped = QFile::remove(path == swapAt ? swapTo : swapAt);
    }
}

// Acts as if another file system were mounted at swapAt.
static bool otherMount(const QString &path, MountId *mount)
{
    if (path == swapAt) {
        ++*mount;
    }

    return true;
}

// Acts as if the mount of swapAt could not be read.
static bool noMount(const QString &path, MountId *)
{
    return path != swapAt;
}

static bool runHooked(void (*hook)(const QString &), const ProjectRef &project, QString *failed)
{
    swapped = false;
    moveRefused = false;
    failed->clear();
    removeStepHook = hook;
    const bool ok = removeProject(project, failed);
    removeStepHook = nullptr;
    return ok;
}

#ifdef Q_OS_LINUX
static bool writeText(const char *path, const QByteArray &text)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
}

static QByteArray bindSource;
static QByteArray bindTarget;
static bool bound = false;
static bool unmounted = false;

static void bindMount(const QString &)
{
    bound = mount(bindSource.constData(), bindTarget.constData(), nullptr, MS_BIND, nullptr) == 0;
}

// Mounts the folder again, after a statx by name saw it unmounted.
static void remount(const QString &path)
{
    if (unmounted && QFile::encodeName(path) == bindTarget) {
        bindMount(path);
    }
}

// Unmounts the folder whenever the delete reads its mount by name, so only a read on the opened folder sees the mount.
// It guards only against a statx read by name.
extern "C" int statx(int dirFd, const char *name, int flags, unsigned int mask, struct statx *stx)
{
    if (removeStepHook == remount && *name != '\0' && bindTarget.endsWith(QByteArray("/").append(name))) {
        unmounted = umount2(bindTarget.constData(), MNT_DETACH) == 0;
    }

    return static_cast<int>(syscall(SYS_statx, dirFd, name, flags, mask, stx));
}

// Runs in a child: 0 if the delete stopped at the bind mount, 1 if not, 2 if this system refuses the mount.
static int deleteOverBindMount(const ProjectRef &project, const QString &outside, bool race)
{
    const QByteArray uid = QByteArray::number(getuid());
    const QByteArray gid = QByteArray::number(getgid());
    const bool mapped = unshare(CLONE_NEWUSER | CLONE_NEWNS) == 0 && writeText("/proc/self/setgroups", "deny")
                        && writeText("/proc/self/uid_map", "0 " + uid + " 1") && writeText("/proc/self/gid_map", "0 " + gid + " 1");
    bindSource = QFile::encodeName(outside);
    bindTarget = QFile::encodeName(project.dir() + "/m");

    if (!mapped) {
        return 2;
    }

    bindMount(QString());
    removeStepHook = race ? remount : nullptr;
    QString failed;
    const bool removed = removeProject(project, &failed);
    return !bound ? 2 : !removed && failed == project.dir() + "/m" ? 0 : 1;
}
#endif

// Only the folder run_home.cmake made may hold these projects and their trash.
static QString testDir()
{
    const QString dir = qEnvironmentVariable("HTTRAQT_TEST_DIR");
    return dir.isEmpty() ? QString() : QFileInfo(dir).canonicalFilePath();
}

// Sets every variable QDir::tempPath() reads, and returns the old values.
static QList<QByteArray> setTemp(const QList<QByteArray> &values)
{
    QList<QByteArray> old;
    int i = 0;

    for (const char *name : {"TMPDIR", "TMP", "TEMP"}) {
        old << qgetenv(name);
        qputenv(name, values.value(i++, values.value(0)));
    }

    return old;
}

static void checkProtected(const QString &home)
{
    const QString base = home + "/protect";
    // Windows keeps the home in the user profile, so only a test home is checked.
    const bool ownHome = sameFolder(home, QDir::homePath());
    expect(QDir().mkpath(base + "/a/b/site") && QDir().mkpath(base + "/t"), "folders for the refusals");
    expect(protectedFolder(QDir::rootPath(), "") && protectedFolder(QDir::rootPath() + "x", ""), "the root and a folder below it");
    expect(!ownHome || (protectedFolder(home, "") && protectedFolder(QFileInfo(home).absolutePath(), "")), "the home and a folder above it");
    const QList<QByteArray> tmp = setTemp({QDir::toNativeSeparators(base + "/t").toUtf8()});
    expect(protectedFolder(base + "/t", ""), "the temporary folder");
    setTemp(tmp);
    expect(!protectedFolder(base + "/t", ""), "a folder that is no temporary folder");
    expect(protectedFolder(base + "/a/b", base + "/a/b") && protectedFolder(base + "/a", base + "/a/b"), "the base path and a folder above it");
    expect(!protectedFolder(base + "/a/b/site", base + "/a/b"), "a project in the base path");
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    expect(protectedFolder(base + "/A", base + "/a/b"), "a folder above the base path, spelled in another case");
#endif
    expect(folderHolds(base + "/a", base + "/a/b/site") && !folderHolds(base + "/a/b/site", base + "/a") && !folderHolds("", base),
           "folderHolds");
#ifndef Q_OS_WIN
    expect(QFile::link(base + "/a", base + "/alias") && QFile::link(base + "/t", base + "/a/b/tmplink"), "links");
    expect(protectedFolder(base + "/alias/b", base + "/a/b"), "the base path through a link");
    const QList<QByteArray> before = setTemp({QDir::toNativeSeparators(base + "/t").toUtf8()});
    expect(!protectedFolder(base + "/alias", base + "/a/b") && !protectedFolder(base + "/a/b/tmplink", ""),
           "a linked folder goes alone, so its target is not checked");
    setTemp(before);
    expect(protectedFolder(base + "/alias", base + "/alias"), "a base path that is itself a link");
    expect(sameFolder(base + "/alias/b", base + "/a/b") && !sameFolder(base + "/a", base + "/a/b") && !sameFolder("", ""),
           "sameFolder follows links");
#endif
}

static void checkTrash(const QString &home)
{
    const QString base = home + "/trash";
#ifdef Q_OS_LINUX
    const QString trash = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/Trash/files/";
#endif
    const ProjectRef site{base, "site"};
    expect(QDir().mkpath(site.dir() + "/hts-cache") && touch(site.dir() + "/index.html") && touch(site.whtt()), "a project to trash");
    expect(trashProject(site) && !QFileInfo::exists(site.dir()) && !QFileInfo::exists(site.whtt()), "the project goes to the trash");
#ifdef Q_OS_LINUX
    expect(QFile::exists(trash + "site/index.html") && QFile::exists(trash + "site.whtt"), "the trash holds it");
#endif

    // A folder with no hts-cache stays, and only its .whtt goes.
    const ProjectRef old{base, "old"};
    expect(QDir().mkpath(old.dir()) && touch(old.dir() + "/linprofile.ini") && touch(old.dir() + "/mine.txt") && touch(old.whtt()),
           "a folder with only a linprofile.ini");
    expect(isProjectDir(old) && !deleteTakesFolder(old), "Delete does not take it");
    expect(trashProject(old) && !QFile::exists(old.whtt()) && QFile::exists(old.dir() + "/mine.txt"), "the trash takes only its .whtt");
    QString failed;
    expect(touch(old.whtt()) && removeProject(old, &failed) && QFile::exists(old.dir() + "/mine.txt"), "and so does removeProject");

#ifndef Q_OS_WIN
    const ProjectRef linked{base, "linked"};
    expect(QDir().mkpath(base + "/target/hts-cache") && QFile::link(base + "/target", linked.dir()) && touch(linked.whtt()), "a linked project");
    expect(trashProject(linked) && !QFileInfo(linked.dir()).isSymLink() && QDir(base + "/target/hts-cache").exists(),
           "Delete removes the link, not its target");
#ifdef Q_OS_LINUX
    expect(!QFileInfo(trash + "linked").isSymLink(), "the link does not go to the trash");
#endif
#endif

    expect(touch(base + "/index.html") && !isHttrackTopIndex(base), "a user's index.html is not HTTrack's");
}

int main()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "temporary folder");
    const QString base = QFileInfo(tmp.path()).canonicalFilePath();
    const QString proj = base + "/site";

    expect(refersTo(projectFromPath(base + "/site.whtt"), base, "site"), "a .whtt names the folder beside it");
    expect(refersTo(projectFromPath(base + "/site.WHTT"), base, "site"), "the extension ignores case");
    expect(refersTo(projectFromPath(proj + "/hts-cache/winprofile.ini"), base, "site"), "winprofile.ini names its project");
    expect(refersTo(projectFromPath(proj + "/linprofile.ini"), base, "site"), "linprofile.ini names its project");
    expect(!projectFromPath(proj + "/winprofile.ini"), "winprofile.ini outside hts-cache");
    expect(!projectFromPath(base + "/notes.txt"), "another file");
    expect(refersTo(projectFromPath(proj + "/hts-cache/WINPROFILE.INI"), base, "site"), "the profile name ignores case");
    expect(!projectFromPath(base + "/.whtt"), "a .whtt with no name");
    expect(!projectFromPath(base + "/..whtt"), "a project named .");
    expect(!projectFromPath(base + "/...whtt"), "a project named ..");
    expect(!projectFromPath(""), "empty path");
    expect(!projectFromPath("/"), "the root");

    expect(cleanProjectName("a/b\\c:d*e?f<g>h|i~j,k") == "a_b_c_d_e_f_g_h_i_j_k", "folder and -O characters become _");
    expect(cleanProjectName("say \"hi\"\tnow ") == "say 'hi' now ", "quotes and controls, spaces kept while typing");
    expect(cleanProjectName("Café ünï") == "Café ünï", "other characters stay");
    expect(usableProjectName(base, "  ../up  ") == ".._up", "trimmed, and no / is left");
    expect(usableProjectName(base, "..").isEmpty() && usableProjectName(base, " . . ").isEmpty(), "dots alone name no folder");
    expect(usableProjectName(base, "site.. ") == "site", "trailing dots go, as Windows drops them");
    expect(usableProjectName(base, " \t ").isEmpty(), "blank");
    expect(usableProjectName(base, "v1.0") == "v1.0", "dots inside a name");
    expect(QDir().mkpath(base + "/a~ b /hts-cache") && QDir().mkpath(base + "/x/y/hts-cache"), "mkpath existing projects");
    expect(usableProjectName(base, "a~ b ") == "a~ b ", "an existing project keeps its name");
    expect(usableProjectName(base, "x/y") == "x_y", "a project in a subfolder is not kept");
    expect(usableProjectName(base, "x\\y") == "x_y", "a project behind a backslash is not kept");
    expect(QDir().mkpath(base + "/x/hts-cache") && usableProjectName(base + "/x/y", "..").isEmpty(), "a parent project is not kept");
    expect(usableProjectName(base + "/x", ".").isEmpty(), "the base project is not kept");
    expect(usableProjectName(base, "\x01" "a\n") == "a", "control characters become spaces, then trimmed");

    expect(!projectFromPath(proj), "a folder that does not exist");
    expect(QDir().mkpath(proj + "/hts-cache"), "mkpath");
    expect(refersTo(projectFromPath(proj + "/"), base, "site"), "a project folder");
    expect(refersTo(projectOfProfile(proj + "/hts-cache/winprofile.ini"), base, "site"), "a profile in hts-cache names its project");
    expect(refersTo(projectOfProfile(proj + "/hts-cache/saved.opt"), base, "site"), "so does any options file there");
    expect(!projectOfProfile(proj + "/saved.opt"), "an options file outside hts-cache");
    expect(!projectOfProfile(""), "no options file");
    expect(refersTo(projectOfProfile(base + "/b/site.whtt/hts-cache/x.opt"), base + "/b", "site.whtt"), "a project folder named like a .whtt");
    expect(refersTo(projectOfProfile(base + "/b/linprofile.ini/hts-cache/x.opt"), base + "/b", "linprofile.ini"),
           "a project folder named linprofile.ini");
    expect(!projectOfProfile("/hts-cache/x.opt"), "an hts-cache at the root");
#ifdef _WIN32
    expect(!projectOfProfile("//server/share/hts-cache/x.opt"), "an hts-cache at a share root");
#endif
    expect(isProjectDir(ProjectRef{base, "site"}), "hts-cache makes a project");
    expect(QDir().mkpath(base + "/old") && touch(base + "/old/linprofile.ini"), "linprofile project");
    expect(isProjectDir(ProjectRef{base, "old"}), "linprofile.ini makes a project");
    expect(QDir().mkpath(base + "/notproj") && touch(base + "/notproj/hts-cache") && !isProjectDir(ProjectRef{base, "notproj"}),
           "a file named hts-cache makes no project");
    expect(projectProfile(base + "/old") == base + "/old/linprofile.ini", "a 1.4 project uses linprofile.ini");
    expect(QDir().mkpath(base + "/old/hts-cache") && touch(base + "/old/hts-cache/winprofile.ini"), "winprofile beside linprofile");
    expect(projectProfile(base + "/old") == base + "/old/hts-cache/winprofile.ini", "winprofile.ini wins, as saving writes it");
    expect(projectProfile(proj).isEmpty(), "no profile");

    const ProjectRef site{base, "site"};
    expect(site.whtt() == base + "/site.whtt", "whtt path");
    expect(writeProjectFile(site) && QFile::exists(site.whtt()), "writes the .whtt");
    expect(writeProjectFile(site), "an existing .whtt is fine");

    // Links inside the project, and the target they point to.
    const QString outside = base + "/outside";
    expect(QDir().mkpath(outside + "/sub"), "mkpath outside");
    expect(touch(outside + "/keep.txt") && touch(outside + "/sub/keep.txt"), "outside files");
    expect(touch(proj + "/index.html") && touch(proj + "/.hidden"), "project files");
    expect(QDir().mkpath(proj + "/www/deep"), "mkpath deep");
    expect(touch(proj + "/www/deep/page.html"), "deep file");
    expect(QFile::link(outside, proj + "/www/dirlink"), "dir link");
    expect(QFile::link(outside + "/keep.txt", proj + "/filelink"), "file link");
    expect(QFile::link(base + "/missing", proj + "/broken"), "broken link");

    QString failed;
    expect(removeProject(site, &failed), "removes the project");
    expect(!QFileInfo::exists(site.whtt()), "the .whtt is gone");
    expect(!QFileInfo(proj).exists() && !QFileInfo(proj).isSymLink(), "the folder is gone");
    expect(QFile::exists(outside + "/keep.txt") && QFile::exists(outside + "/sub/keep.txt"), "link targets are kept");

    // The project folder itself is a link.
    expect(QFile::link(outside, proj), "project folder link");
    expect(touch(site.whtt()), "whtt for the link");
    expect(removeProject(site, &failed), "removes a linked project");
    expect(!QFileInfo(proj).isSymLink(), "the link is gone");
    expect(QFile::exists(outside + "/keep.txt") && QFile::exists(outside + "/sub/keep.txt"), "the linked folder is kept");

    // A .whtt beside a folder that is no project keeps the folder.
    const ProjectRef other{base, "outside"};
    expect(touch(other.whtt()), "whtt beside outside");
    expect(removeProject(other, &failed), "removes the .whtt");
    expect(!QFile::exists(other.whtt()), "that .whtt is gone");
    expect(QFile::exists(outside + "/keep.txt"), "a folder with no project is kept");

    expect(removeProject(ProjectRef{base, "never"}, &failed), "nothing to remove");

#ifndef Q_OS_WIN
    // A linprofile.ini link does not make a folder a project.
    const ProjectRef fake{base, "fake"};
    expect(QDir().mkpath(fake.dir()) && touch(fake.dir() + "/mine.txt"), "fake folder");
    expect(QFile::link(base + "/old/linprofile.ini", fake.dir() + "/linprofile.ini"), "linprofile.ini link");
    expect(!isProjectDir(fake), "a linprofile.ini link is no project");
    expect(touch(fake.whtt()) && removeProject(fake, &failed), "removes the fake .whtt");
    expect(QFile::exists(fake.dir() + "/mine.txt"), "the fake folder is kept");

    // A linked hts-cache folder, for example on another disk, makes a project. Deleting it removes the link only.
    const ProjectRef linkedCache{base, "movedcache"};
    expect(QDir().mkpath(base + "/othercache") && touch(base + "/othercache/new.ndx"), "a cache on another disk");
    expect(QDir().mkpath(linkedCache.dir()) && QFile::link(base + "/othercache", linkedCache.dir() + "/hts-cache"), "hts-cache link");
    expect(isProjectDir(linkedCache), "a linked hts-cache makes a project");
    expect(refersTo(droppedProject({QUrl::fromLocalFile(linkedCache.dir())}), base, "movedcache"), "and can be dropped");
    expect(removeProject(linkedCache, &failed) && !QFileInfo(linkedCache.dir()).exists(), "removes it");
    expect(QFile::exists(base + "/othercache/new.ndx"), "the linked folder is kept");

    // An hts-cache link to a folder with no cache does not make a user folder a project.
    const ProjectRef stray{base, "stray"};
    expect(QDir().mkpath(stray.dir()) && touch(stray.dir() + "/mine.txt") && QFile::link(base + "/x", stray.dir() + "/hts-cache"),
           "a stray hts-cache link");
    expect(!isProjectDir(stray), "a linked hts-cache with no cache is no project");
    expect(touch(stray.whtt()) && removeProject(stray, &failed) && QFile::exists(stray.dir() + "/mine.txt"), "Delete keeps that folder");
#endif

    // A dangling .whtt link goes too.
    expect(QFile::link(base + "/missing", base + "/dangling.whtt"), "dangling .whtt link");
    expect(removeProject(ProjectRef{base, "dangling"}, &failed), "removes a dangling .whtt");
    expect(!QFileInfo(base + "/dangling.whtt").isSymLink(), "the dangling .whtt is gone");

#ifndef Q_OS_WIN
    // A file that cannot be removed stops the delete and is named.
    const ProjectRef locked{base, "locked"};
    expect(QDir().mkpath(locked.dir() + "/hts-cache/sub") && touch(locked.dir() + "/hts-cache/sub/f"), "locked project");
    expect(QFile::setPermissions(locked.dir() + "/hts-cache/sub", QFile::ReadOwner | QFile::ExeOwner), "lock sub");
    failed.clear();
    expect(!removeProject(locked, &failed), "a locked file fails the delete");
    expect(failed == locked.dir() + "/hts-cache/sub/f", "the locked file is named");
    QFile::setPermissions(locked.dir() + "/hts-cache/sub", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    // A folder swapped for a link during the delete stops it, and the link target is kept.
    const ProjectRef raced{base, "raced"};
    expect(QDir().mkpath(raced.dir() + "/hts-cache") && QDir().mkpath(raced.dir() + "/d") && touch(raced.dir() + "/d/x"), "raced project");
    swapAt = raced.dir() + "/d";
    swapTo = outside;
    expect(!runHooked(swapForLink, raced, &failed) && swapped, "a swapped folder fails the delete");
    expect(failed == swapAt && QFile::exists(outside + "/keep.txt") && QFile::exists(outside + "/sub/keep.txt"), "its target is kept");
#endif

    // A folder swapped for another real folder stops the delete.
    const ProjectRef refolder{base, "refolder"};
    expect(QDir().mkpath(refolder.dir() + "/hts-cache") && QDir().mkpath(refolder.dir() + "/d") && QDir().mkpath(base + "/victim"), "refolder");
    expect(touch(base + "/victim/keep.txt"), "victim file");
    swapAt = refolder.dir() + "/d";
    swapTo = base + "/victim";
    const bool refolderRemoved = runHooked(swapForFolder, refolder, &failed);
    logSwap("refolder");
    expect(!refolderRemoved && swapped, "a folder swapped for another fails the delete");
    expect(failed == swapAt && QFile::exists(swapAt + "/keep.txt"), "the other folder is kept");

#ifndef Q_OS_WIN
    // A link to the folder's own new place is not followed either.
    const ProjectRef selfLink{base, "selflink"};
    expect(QDir().mkpath(selfLink.dir() + "/hts-cache") && QDir().mkpath(selfLink.dir() + "/d") && touch(selfLink.dir() + "/d/x"), "selflink");
    swapAt = selfLink.dir() + "/d";
    expect(!runHooked(swapForSelfLink, selfLink, &failed) && swapped, "a folder swapped for a link to itself fails the delete");
    expect(failed == swapAt && QFile::exists(swapAt + ".away/x"), "its content is kept");

    // A folder swapped for a link while it is emptied: what is left is removed through the open folder, not the link.
    const ProjectRef ancestor{base, "ancestor"};
    expect(QDir().mkpath(ancestor.dir() + "/hts-cache") && QDir().mkpath(ancestor.dir() + "/d") && touch(ancestor.dir() + "/d/x"), "ancestor");
    expect(touch(outside + "/x"), "outside x");
    swapAt = ancestor.dir() + "/d";
    swapTo = outside;
    expect(!runHooked(swapAncestor, ancestor, &failed) && swapped, "an emptied folder swapped for a link fails the delete");
    expect(failed == swapAt && QFile::exists(outside + "/x") && !QFile::exists(swapAt + ".away/x"), "the link target is kept");
#else
    // A junction is removed as a link, and its target is kept.
    const ProjectRef joined{base, "joined"};
    expect(QDir().mkpath(joined.dir() + "/hts-cache") && junction(joined.dir() + "/hts-cache/j", outside), "a project with a junction");
    expect(removeProject(joined, &failed) && !QFileInfo::exists(joined.dir()), "removes the project with a junction");
    expect(QFile::exists(outside + "/keep.txt") && QFile::exists(outside + "/sub/keep.txt"), "the junction target is kept");
    const ProjectRef joinedDir{base, "joineddir"};
    expect(QDir().mkpath(base + "/jtarget/hts-cache") && touch(base + "/jtarget/hts-cache/f") && junction(joinedDir.dir(), base + "/jtarget"),
           "a project folder that is a junction");
    expect(removeProject(joinedDir, &failed) && !QFileInfo(joinedDir.dir()).isJunction(), "removes the junction");
    expect(QFile::exists(base + "/jtarget/hts-cache/f"), "the joined folder is kept");

    // A folder swapped for a junction after it was listed is removed as a link.
    const ProjectRef raced{base, "raced"};
    expect(QDir().mkpath(raced.dir() + "/hts-cache") && QDir().mkpath(raced.dir() + "/d") && touch(raced.dir() + "/d/x"), "raced project");
    swapAt = raced.dir() + "/d";
    swapTo = outside;
    expect(runHooked(swapForJunction, raced, &failed) && swapped && !QFileInfo::exists(raced.dir()), "a swapped folder is removed");
    expect(QFile::exists(outside + "/keep.txt") && QFile::exists(outside + "/sub/keep.txt"), "its junction target is kept");

    // A folder swapped for a junction while it is emptied stops the delete.
    const ProjectRef ancestor{base, "ancestor"};
    expect(QDir().mkpath(ancestor.dir() + "/hts-cache") && QDir().mkpath(ancestor.dir() + "/d") && touch(ancestor.dir() + "/d/x"), "ancestor");
    expect(touch(outside + "/x"), "outside x");
    swapAt = ancestor.dir() + "/d";
    swapTo = outside;
    const bool ancestorRemoved = runHooked(swapAncestorJunction, ancestor, &failed);
    logSwap("ancestor");
    expect(moveRefused || (!ancestorRemoved && swapped), "an emptied folder swapped for a junction fails the delete");
    expect(QFile::exists(outside + "/x") && !QFileInfo::exists(swapAt + ".away"), "the junction target is kept");

    // A folder symbolic link is removed as a link, and its target is kept.
    const ProjectRef symlinked{base, "symlinked"};
    expect(QDir().mkpath(symlinked.dir() + "/hts-cache") && folderSymlink(symlinked.dir() + "/hts-cache/s", outside), "a project with a symlink");
    expect(removeProject(symlinked, &failed) && !QFileInfo::exists(symlinked.dir()), "removes the project with a folder symlink");
    expect(QFile::exists(outside + "/keep.txt") && QFile::exists(outside + "/sub/keep.txt"), "the symlink target is kept");

    // A tagged folder that is no link is emptied and removed.
    const ProjectRef tagged{base, "tagged"};
    expect(QDir().mkpath(tagged.dir() + "/hts-cache/t") && taggedFolder(tagged.dir() + "/hts-cache/t", "f"), "a project with a tagged folder");
    expect(removeProject(tagged, &failed) && !QFileInfo::exists(tagged.dir()), "removes the project with a tagged folder");

    // Past 260 characters, Windows wants a \\?\ path.
    const ProjectRef longRef{base + "/" + QString(120, QChar('l')) + "/" + QString(120, QChar('m')), "long"};
    expect(longRef.dir().size() > 260 && QDir().mkpath(longRef.dir() + "/hts-cache") && touch(longRef.dir() + "/f"), "long project");
    expect(removeProject(longRef, &failed) && !QFileInfo::exists(longRef.dir()), "a project past 260 characters is removed");
#endif

    // A listed name that reaches another folder or a stream is refused.
    expect(isPlainEntryName("a.txt") && isPlainEntryName("..a") && isPlainEntryName("a b"), "plain names are accepted");
    expect(!isPlainEntryName("") && !isPlainEntryName(".") && !isPlainEntryName(".."), "dot names are refused");
    expect(!isPlainEntryName("a\\b") && !isPlainEntryName("a/b") && !isPlainEntryName("f:s"), "names with a separator are refused");

    // An entry removed by someone else during the delete is fine.
    const ProjectRef sibling{base, "sibling"};
    expect(QDir().mkpath(sibling.dir() + "/hts-cache") && touch(sibling.dir() + "/a") && touch(sibling.dir() + "/b"), "sibling");
    swapAt = sibling.dir() + "/a";
    swapTo = sibling.dir() + "/b";
    expect(runHooked(removeSibling, sibling, &failed) && swapped && !QFileInfo::exists(sibling.dir()), "a vanished entry is skipped");

    // A mount point inside the project is never entered.
    const ProjectRef mounted{base, "mounted"};
    expect(QDir().mkpath(mounted.dir() + "/hts-cache") && QDir().mkpath(mounted.dir() + "/m") && touch(mounted.dir() + "/m/f"), "mounted project");
    swapAt = mounted.dir() + "/m";
    mountIdHook = otherMount;
    failed.clear();
    expect(!removeProject(mounted, &failed) && failed == swapAt && QFile::exists(swapAt + "/f"), "the mount is kept");
    const ProjectRef unread{base, "unreadmount"};
    expect(QDir().mkpath(unread.dir() + "/hts-cache") && QDir().mkpath(unread.dir() + "/m") && touch(unread.dir() + "/m/f"), "unread mount project");
    swapAt = unread.dir() + "/m";
    mountIdHook = noMount;
    failed.clear();
    expect(!removeProject(unread, &failed) && failed == swapAt && QFile::exists(swapAt + "/f"), "a folder whose mount cannot be read is kept");
    mountIdHook = nullptr;

#ifndef Q_OS_WIN
    // An unreadable empty folder goes, an unreadable full one stops the delete.
    const ProjectRef closed{base, "closed"};
    expect(QDir().mkpath(closed.dir() + "/hts-cache") && QDir().mkpath(closed.dir() + "/empty"), "closed project");
    expect(QFile::setPermissions(closed.dir() + "/empty", {}), "lock empty");
    expect(removeProject(closed, &failed) && !QFileInfo::exists(closed.dir()), "an unreadable empty folder is removed");
    expect(QDir().mkpath(closed.dir() + "/hts-cache/full") && touch(closed.dir() + "/hts-cache/full/f"), "closed again");
    expect(QFile::setPermissions(closed.dir() + "/hts-cache/full", QFile::WriteOwner | QFile::ExeOwner), "lock full");
    failed.clear();
    expect(!removeProject(closed, &failed) && failed == closed.dir() + "/hts-cache/full", "an unreadable full folder is named");
    QFile::setPermissions(closed.dir() + "/hts-cache/full", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    // A folder that can be listed but not entered stops the delete.
    const ProjectRef listOnly{base, "listonly"};
    expect(QDir().mkpath(listOnly.dir() + "/hts-cache/r") && touch(listOnly.dir() + "/hts-cache/r/f"), "list-only project");
    expect(QFile::setPermissions(listOnly.dir() + "/hts-cache/r", QFile::ReadOwner), "lock r");
    failed.clear();
#ifdef Q_OS_LINUX
    const QString unreadable = listOnly.dir() + "/hts-cache/r/f"; // O_PATH enters it, its entry cannot be read
#else
    const QString unreadable = listOnly.dir() + "/hts-cache/r"; // O_SEARCH needs search permission to open it
#endif
    expect(!removeProject(listOnly, &failed) && failed == unreadable, "an entry that cannot be read is named");
    QFile::setPermissions(listOnly.dir() + "/hts-cache/r", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    // A base folder others may only write and enter still allows the delete.
    const ProjectRef writeOnly{base + "/wo", "p"};
    expect(QDir().mkpath(writeOnly.dir() + "/hts-cache") && touch(writeOnly.whtt()), "write-only base");
    expect(QFile::setPermissions(writeOnly.baseDir, QFile::WriteOwner | QFile::ExeOwner), "lock base");
    expect(removeProject(writeOnly, &failed), "a write-only base folder allows the delete");
    QFile::setPermissions(writeOnly.baseDir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    expect(!QFileInfo::exists(writeOnly.dir()), "the project in a write-only base is gone");
#endif

    // A hostile, very deep tree stops the delete.
    const ProjectRef deepTree{base, "deep"};
    const QString bottom = deepTree.dir() + QString("/d").repeated(300);
    expect(QDir().mkpath(deepTree.dir() + "/hts-cache") && QDir().mkpath(bottom) && touch(bottom + "/f"), "deep project");
    expect(!removeProject(deepTree, &failed) && QFile::exists(bottom + "/f"), "a too deep tree is refused");

#ifdef Q_OS_LINUX
    // A bind mount keeps the file system's device, so only a real mount shows that it is not entered.
    const bool raceModes[] = {false, true};

    for (const bool race : raceModes) {
        const ProjectRef bindProject{base, race ? "boundrace" : "bound"};
        const QString source = bindProject.dir() + "src";
        expect(QDir().mkpath(bindProject.dir() + "/hts-cache") && QDir().mkpath(bindProject.dir() + "/m") && QDir().mkpath(source), "bound");
        expect(touch(source + "/f"), "bind source file");
        const pid_t child = fork();

        if (child == 0) {
            _exit(deleteOverBindMount(bindProject, source, race));
        }

        int status = 0;
        expect(child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status), "bind mount child");

        if (WEXITSTATUS(status) == 2) {
            printf("SKIP: this system refuses an unprivileged bind mount\n");
        } else {
            expect(WEXITSTATUS(status) == 0 && QFile::exists(source + "/f"), race ? "a mount is read from the opened folder, not by name"
                   : "a bind mount inside the project is never entered");
        }
    }

#endif

    expect(!droppedProject({QUrl::fromLocalFile(base + "/gone.whtt")}), "a dropped missing .whtt");
    expect(touch(base + "/site.whtt") && refersTo(droppedProject({QUrl::fromLocalFile(base + "/site.whtt")}), base, "site"), "a dropped .whtt");
    expect(!droppedProject({QUrl::fromLocalFile(base + "/a.whtt"), QUrl::fromLocalFile(base + "/b.whtt")}), "two dropped files");
    expect(!droppedProject({QUrl("https://example.com/site.whtt")}), "a dropped web address");
    const QString siteWhtt = base + "/site.whtt";
    expect(!droppedProject({QUrl("file:////" + (siteWhtt.startsWith('/') ? siteWhtt.mid(1) : siteWhtt))}),
           "a //path names another host on Windows, so it is not looked at"); // Linux reads it locally
    expect(isNetworkFile(QUrl("file://h/s")) && isNetworkFile(QUrl("FILE:////h/s")) && isNetworkFile(QUrl("file:///%5C%5Ch/s"))
           && isNetworkFile(QUrl("file:///%5Ch/s")) && isNetworkFile(QUrl("file:///x/..//h/s"))
           && isNetworkFile(QUrl("file:///x/%2E%2E//h/s")) && isNetworkFile(QUrl("file:///.//h/s"))
           && isNetworkFile(QUrl("file:///%3F%3F/UNC/h/s")), "files on another host");
    expect(!isNetworkFile(QUrl::fromLocalFile(siteWhtt)) && !isNetworkFile(QUrl("https://h/s")), "a local file and a web address");
    expect(QDir().mkpath(base + "/plain") && !droppedProject({QUrl::fromLocalFile(base + "/plain")}), "a dropped plain folder");
    expect(QDir().mkpath(base + "/cached/hts-cache") && refersTo(droppedProject({QUrl::fromLocalFile(base + "/cached")}), base, "cached"),
           "a dropped project folder");
    expect(!droppedProject({}), "an empty drop");

#ifndef Q_OS_WIN
    // Project files are never written through a link, but a linked folder is followed, as the engine does.
    const QString lp = base + "/links";
    const QString victim = base + "/victim.txt";
    QFile v(victim);
    expect(v.open(QIODevice::WriteOnly) && v.write("keep\n") == 5, "victim file");
    v.close();
    expect(QFile::setPermissions(victim, sharedMode), "shared victim");
    expect(QDir().mkpath(lp + "/hts-cache") && touch(lp + "/linprofile.ini"), "links project");
    expect(!isLinkFile(lp + "/hts-cache/winprofile.ini") && !isLinkFile(lp + "/hts-cache"), "no link yet");
    expect(QFile::link(victim, lp + "/hts-cache/winprofile.ini"), "winprofile.ini link");
    expect(isLinkFile(lp + "/hts-cache/winprofile.ini"), "a file link is seen");
    expect(projectProfile(lp) == lp + "/linprofile.ini", "a winprofile.ini link is not read");
    expect(!prepareSettingsFile(lp + "/hts-cache/winprofile.ini"), "a profile link is not saved");
    expect(!makePrivateFile(lp + "/hts-cache/winprofile.ini"), "a link is not made private");
    expect(QFile::link(victim, lp + "/hts-cache/interrupted.lock"), "lock link");
    expect(!markInterrupted(lp, true), "a lock link is refused");
    expect(touch(lp + "/hts-cache/new.zip") && QFile::link(victim, lp + "/hts-cache/doit.log"), "doit.log link");
    expect(!resetOptionsLog(lp), "a doit.log link is refused");
    QFile r(victim);
    expect(r.open(QIODevice::ReadOnly) && r.readAll() == "keep\n" && !isPrivate(victim), "the link target keeps its content and mode");
    r.close();

    const QString dangling = lp + "/dangling";
    expect(QFile::link(base + "/created.txt", dangling), "dangling link");
    expect(!writePrivateFile(dangling), "a dangling link is not written");
    expect(!prepareSettingsFile(dangling), "nor readied for settings");
    expect(!makePrivateFile(dangling), "nor made private");
    expect(!QFile::exists(base + "/created.txt"), "a dangling link creates nothing");

    expect(writePrivateFile(lp + "/hts-cache/new.lock", "abc") && isPrivate(lp + "/hts-cache/new.lock"), "a new file is private");
    expect(touch(lp + "/hts-cache/old.lock") && QFile::setPermissions(lp + "/hts-cache/old.lock", sharedMode),
           "a shared file");
    expect(writePrivateFile(lp + "/hts-cache/old.lock") && isPrivate(lp + "/hts-cache/old.lock") && QFileInfo(lp + "/hts-cache/old.lock").size() == 0,
           "a regular file is replaced by a private one");
    expect(!writePrivateFile(lp + "/hts-cache"), "a folder is not replaced");
    expect(prepareSettingsFile(lp + "/hts-cache/fresh.ini") && isPrivate(lp + "/hts-cache/fresh.ini"), "a new settings file is private");
    expect(touch(lp + "/shared.ini") && QFile::setPermissions(lp + "/shared.ini", sharedMode),
           "a shared settings file");
    expect(prepareSettingsFile(lp + "/shared.ini") && isPrivate(lp + "/shared.ini"), "an existing settings file becomes private");
    expect(touch(lp + "/old.ini") && makePrivateFile(lp + "/old.ini") && isPrivate(lp + "/old.ini"), "an old file becomes private");
    expect(touch(lp + "/readonly.ini") && QFile::setPermissions(lp + "/readonly.ini", QFileDevice::ReadOwner | QFileDevice::ReadOther)
           && makePrivateFile(lp + "/readonly.ini")
           && ownerMode(lp + "/readonly.ini") == QFileDevice::ReadOwner,
           "a read-only file stays read-only");
    expect(touch(lp + "/open.ini") && QFile::setPermissions(lp + "/open.ini", sharedMode | QFileDevice::WriteGroup | QFileDevice::WriteOther)
           && makePrivateFile(lp + "/open.ini") && ownerMode(lp + "/open.ini") == (QFileDevice::ReadOwner | QFileDevice::WriteOwner),
           "a file anyone can write loses every right of others");
    expect(touch(lp + "/owner-ro.ini") && QFile::setPermissions(lp + "/owner-ro.ini", QFileDevice::ReadOwner)
           && makePrivateFile(lp + "/owner-ro.ini") && ownerMode(lp + "/owner-ro.ini") == QFileDevice::ReadOwner,
           "a 0400 file stays 0400");

    // WinHTTrack's check_continue: a .zip, or a .dat with its .ndx.
    const struct {
        QStringList files;
        bool isNew, isOld;
    } caches[] = {
        {{}, false, false},
        {{"new.ndx"}, false, false},
        {{"new.dat"}, false, false},
        {{"new.zip"}, true, false},
        {{"new.dat", "new.ndx"}, true, false},
        {{"old.zip"}, false, true},
        {{"old.dat", "old.ndx"}, false, true},
        {{"old.ndx", "new.dat"}, false, false},
    };
    int n = 0;

    for (const auto &c : caches) {
        const QString dir = base + "/cache" + QString::number(n++);
        expect(QDir().mkpath(dir + "/hts-cache"), "cache folder");

        for (const QString &f : c.files) {
            expect(touch(dir + "/hts-cache/" + f), "cache file");
        }

        expect(hasMirrorCache(dir) == c.isNew && hasMirrorCache(dir, "new") == c.isNew, "hasMirrorCache new");
        expect(hasMirrorCache(dir, "old") == c.isOld, "hasMirrorCache old");
    }

    const QString plain = base + "/plain-project";
    expect(QDir().mkpath(plain + "/hts-cache"), "plain project");
    expect(resetOptionsLog(plain) && !QFile::exists(plain + "/hts-cache/doit.log"), "no cache, no doit.log");
    expect(touch(plain + "/hts-cache/new.ndx") && resetOptionsLog(plain) && !QFile::exists(plain + "/hts-cache/doit.log"),
           "an index alone is no cache, so no doit.log");
    expect(touch(plain + "/hts-cache/new.dat") && touch(plain + "/hts-cache/doit.log"), "a cache and an old doit.log");
    QFile log(plain + "/hts-cache/doit.log");
    expect(log.open(QIODevice::WriteOnly) && log.write("old") == 3, "old options");
    log.close();
    expect(resetOptionsLog(plain) && QFileInfo(plain + "/hts-cache/doit.log").size() == 0,
           "a cache empties doit.log");

    const QString shipped = base + "/shipped-log";
    const QString shippedLog = shipped + "/hts-cache/doit.log";
    expect(QDir().mkpath(shipped + "/hts-cache") && touch(shipped + "/hts-cache/old.zip"), "shipped project, old cache only");
    expect(resetOptionsLog(shipped) && !QFile::exists(shippedLog), "no doit.log, nothing to empty");
    QFile oldLog(shippedLog);
    expect(oldLog.open(QIODevice::WriteOnly) && oldLog.write("x") == 1, "old options");
    oldLog.close();
    expect(resetOptionsLog(shipped) && QFileInfo(shippedLog).size() == 0, "doit.log is emptied without a new cache");
    expect(QFile::remove(shippedLog) && QFile::link(base + "/made.txt", shippedLog), "dangling doit.log");
    expect(!resetOptionsLog(shipped) && !QFile::exists(base + "/made.txt"), "a dangling doit.log is refused");

    expect(engineKeepsPath("/home/me/websites/site 1.0"), "an ordinary path");
    for (const char *p : {"/a,b", "/a\"b", "/a\tb", "/a\nb", "~/a", "-&x/p", "/a#"}) {
        expect(!engineKeepsPath(p), QByteArray("the engine changes ").append(p).constData());
    }
#ifndef Q_OS_WIN
    expect(!engineKeepsPath("/a\\b"), "the engine reads a backslash as a slash");
#endif

    expect(markInterrupted(plain, true) && QFile::exists(plain + "/hts-cache/interrupted.lock"), "an interrupted mirror leaves the lock");
    expect(markInterrupted(plain, false) && !QFile::exists(plain + "/hts-cache/interrupted.lock"), "a finished mirror removes it");

    // A linked hts-cache folder is the user's choice, for example another disk.
    const QString moved = base + "/moved";
    const QString cacheLink = base + "/cachelink";
    expect(QDir().mkpath(moved) && QDir().mkpath(cacheLink) && QFile::link(moved, cacheLink + "/hts-cache"), "hts-cache link");
    expect(touch(moved + "/winprofile.ini") && projectProfile(cacheLink) == cacheLink + "/hts-cache/winprofile.ini",
           "a profile in a linked folder is read");
    expect(QFile::setPermissions(moved + "/winprofile.ini", sharedMode) && prepareSettingsFile(cacheLink + "/hts-cache/winprofile.ini")
           && isPrivate(moved + "/winprofile.ini"), "and readied");
    expect(markInterrupted(cacheLink, true) && QFile::exists(moved + "/interrupted.lock"), "a lock goes there too");

    expect(QFile::link(base + "/made.txt", base + "/trap.whtt"), "dangling .whtt link");
    expect(!writeProjectFile(ProjectRef{base, "trap"}) && !QFile::exists(base + "/made.txt"), "a dangling .whtt makes nothing");
#endif

#ifdef Q_OS_WIN
    // Secret files must not inherit a base folder that everyone reads.
    const QString shared = base + "/shared";
    const QString cache = shared + "/site/hts-cache";
    expect(QDir().mkpath(shared) && shareWithEveryone(shared) && QDir().mkpath(cache), "a folder everyone reads");
    expect(touch(cache + "/doit.log") && touch(cache + "/old.ini") && !onlyOwnerReads(cache + "/doit.log"),
           "a plain new file there lets everyone read it");
    expect(resetOptionsLog(shared + "/site") && onlyOwnerReads(cache + "/doit.log"), "doit.log is owner-only");
    expect(markInterrupted(shared + "/site", true) && onlyOwnerReads(cache + "/interrupted.lock"), "the lock is owner-only");
    expect(prepareSettingsFile(cache + "/winprofile.ini") && onlyOwnerReads(cache + "/winprofile.ini"),
           "a new winprofile.ini is owner-only");
    expect(onlyOwnerReads(cache) && touch(cache + "/cookies-engine.txt") && onlyOwnerReads(cache + "/cookies-engine.txt"),
           "and hts-cache passes owner-only rights to the files the engine makes there");
    expect(touch(shared + "/site/index.html") && !onlyOwnerReads(shared + "/site/index.html"), "the mirror folder keeps its rights");
    expect(touch(shared + "/only-system.txt") && setAcl(shared + "/only-system.txt", "D:P(A;;FA;;;SY)(A;;FA;;;BA)")
           && !onlyOwnerReads(shared + "/only-system.txt"), "the ACL check wants the user's own entry");
    expect(touch(shared + "/everyone-dac.txt") && setAcl(shared + "/everyone-dac.txt", "D:P(A;;FA;;;" + currentUserSid() + ")(A;;WD;;;WD)")
           && !onlyOwnerReads(shared + "/everyone-dac.txt"), "and refuses anyone else who may change the rights");
    const QString hardLink = QDir::toNativeSeparators(shared + "/hardlink.ini");
    expect(touch(shared + "/linked.ini") && CreateHardLinkW(reinterpret_cast<LPCWSTR>(hardLink.utf16()),
            reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(shared + "/linked.ini").utf16()), nullptr), "a hard link");
    expect(!makePrivateFile(hardLink) && !prepareSettingsFile(hardLink) && !onlyOwnerReads(shared + "/linked.ini"),
           "a hard link is refused");
    // Past 260 characters, Windows wants a \\?\ path.
    const QString deep = shared + "/" + QString(120, QChar('d')) + "/" + QString(120, QChar('e')) + "/site/hts-cache";
    expect(deep.size() > 260 && QDir().mkpath(deep) && prepareSettingsFile(deep + "/winprofile.ini")
           && onlyOwnerReads(deep + "/winprofile.ini") && onlyOwnerReads(deep), "a profile in a long path is owner-only");
    QSettings deepSaved(deep + "/winprofile.ini", QSettings::IniFormat);
    deepSaved.setValue("Proxy", "u:S3CRET@h");
    expect(touch(deep + "/old.ini") && prepareSettingsFile(deep + "/old.ini") && onlyOwnerReads(deep + "/old.ini")
           && syncPrivateSettings(deepSaved) && onlyOwnerReads(deep + "/winprofile.ini"), "and stays so when saved");
    expect(prepareSettingsFile(cache + "/old.ini") && onlyOwnerReads(cache + "/old.ini"), "an existing profile becomes owner-only");
    expect(writePrivateFile(cache + "/cookies.txt", "c") && onlyOwnerReads(cache + "/cookies.txt"), "a copied jar is owner-only");
    QFile back(cache + "/cookies.txt");
    expect(back.open(QIODevice::ReadOnly) && back.readAll() == "c", "the owner still reads it");
    QSettings saved(cache + "/winprofile.ini", QSettings::IniFormat);
    saved.setValue("Proxy", "u:S3CRET@h");
    expect(syncPrivateSettings(saved) && onlyOwnerReads(cache + "/winprofile.ini"), "a saved profile stays owner-only");
#endif

    QStringList recent = addRecentProject({}, "a", 4);
    recent = addRecentProject(recent, "b", 4);
    recent = addRecentProject(recent, "a", 4);
    expect(recent == QStringList({"a", "b"}), "a repeated project moves to the front");
    for (const char *p : {"c", "d", "e"}) {
        recent = addRecentProject(recent, p, 4);
    }
    expect(recent == QStringList({"e", "d", "c", "a"}), "the oldest drops past the maximum");

    expect(projectArgument({}).isEmpty() && projectArgument({"httraqt"}).isEmpty(), "no project argument");
    expect(projectArgument({"httraqt", "a.whtt"}) == "a.whtt", "one project argument");
    expect(projectArgument({"httraqt", "a.whtt", "b.whtt"}) == "a.whtt", "only the first argument is the project");
    expect(projectArgument({"httraqt", "/home/me/My Sites"}) == "/home/me/My Sites", "a folder with a space");
    expect(projectArgument({"httraqt", "--", "-odd.whtt"}) == "-odd.whtt", "a path that starts with a dash");
    expect(projectArgument({"httraqt", "--version"}).isEmpty(), "an option is not a project");

    if (failures == 0) {
        std::printf("PASS\n");
    }

    const QString home = testDir();

    if (!home.isEmpty()) {
        checkProtected(home);
        checkTrash(home);
    }

    return exitCode();
}
