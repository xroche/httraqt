// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include "projectfiles.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static bool touch(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly);
}

#ifndef Q_OS_WIN
static bool isPrivate(const QString &path)
{
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                            | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    return QFileInfo::exists(path) && (QFileInfo(path).permissions() & others) == 0;
}
#endif

static bool refersTo(const std::optional<ProjectRef> &p, const QString &base, const QString &name)
{
    return p && p->baseDir == base && p->name == name;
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

    expect(!projectFromPath(proj), "a folder that does not exist");
    expect(QDir().mkpath(proj + "/hts-cache"), "mkpath");
    expect(refersTo(projectFromPath(proj + "/"), base, "site"), "a project folder");
    expect(isProjectDir(ProjectRef{base, "site"}), "hts-cache makes a project");
    expect(QDir().mkpath(base + "/old") && touch(base + "/old/linprofile.ini"), "linprofile project");
    expect(isProjectDir(ProjectRef{base, "old"}), "linprofile.ini makes a project");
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
    // Links named like HTTrack files do not make a folder a project.
    const ProjectRef fake{base, "fake"};
    expect(QDir().mkpath(fake.dir()) && touch(fake.dir() + "/mine.txt"), "fake folder");
    expect(QFile::link(base + "/old", fake.dir() + "/hts-cache"), "hts-cache link");
    expect(QFile::link(base + "/old/linprofile.ini", fake.dir() + "/linprofile.ini"), "linprofile.ini link");
    expect(!isProjectDir(fake), "links named hts-cache or linprofile.ini are no project");
    expect(touch(fake.whtt()) && removeProject(fake, &failed), "removes the fake .whtt");
    expect(QFile::exists(fake.dir() + "/mine.txt"), "the fake folder is kept");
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
#endif

    expect(!droppedProject({QUrl::fromLocalFile(base + "/gone.whtt")}), "a dropped missing .whtt");
    expect(touch(base + "/site.whtt") && refersTo(droppedProject({QUrl::fromLocalFile(base + "/site.whtt")}), base, "site"), "a dropped .whtt");
    expect(!droppedProject({QUrl::fromLocalFile(base + "/a.whtt"), QUrl::fromLocalFile(base + "/b.whtt")}), "two dropped files");
    expect(!droppedProject({QUrl("https://example.com/site.whtt")}), "a dropped web address");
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
    expect(QFile::setPermissions(victim, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadOther), "shared victim");
    expect(QDir().mkpath(lp + "/hts-cache") && touch(lp + "/linprofile.ini"), "links project");
    expect(!isLinkFile(lp + "/hts-cache/winprofile.ini") && !isLinkFile(lp + "/hts-cache"), "no link yet");
    expect(QFile::link(victim, lp + "/hts-cache/winprofile.ini"), "winprofile.ini link");
    expect(isLinkFile(lp + "/hts-cache/winprofile.ini"), "a file link is seen");
    expect(projectProfile(lp) == lp + "/linprofile.ini", "a winprofile.ini link is not read");
    expect(!prepareSettingsFile(lp + "/hts-cache/winprofile.ini"), "a profile link is not saved");
    expect(!readyProjectProfile(lp), "a project whose profile is a link is not saved");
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
    makeConfigPrivate(dangling);
    expect(!QFile::exists(base + "/created.txt"), "a dangling link creates nothing");

    expect(writePrivateFile(lp + "/hts-cache/new.lock", "abc") && isPrivate(lp + "/hts-cache/new.lock"), "a new file is private");
    expect(touch(lp + "/hts-cache/old.lock") && QFile::setPermissions(lp + "/hts-cache/old.lock", QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadOther),
           "a shared file");
    expect(writePrivateFile(lp + "/hts-cache/old.lock") && isPrivate(lp + "/hts-cache/old.lock") && QFileInfo(lp + "/hts-cache/old.lock").size() == 0,
           "a regular file is replaced by a private one");
    expect(!writePrivateFile(lp + "/hts-cache"), "a folder is not replaced");
    expect(prepareSettingsFile(lp + "/hts-cache/fresh.ini") && isPrivate(lp + "/hts-cache/fresh.ini"), "a new settings file is private");
    expect(touch(lp + "/shared.ini") && QFile::setPermissions(lp + "/shared.ini", QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadOther),
           "a shared settings file");
    expect(prepareSettingsFile(lp + "/shared.ini") && isPrivate(lp + "/shared.ini"), "an existing settings file becomes private");
    expect(touch(lp + "/old.ini") && makePrivateFile(lp + "/old.ini") && isPrivate(lp + "/old.ini"), "an old file becomes private");
    makeConfigPrivate(lp + "/config/new.conf");
    expect(isPrivate(lp + "/config/new.conf"), "a missing config and its folder are made, private");
    expect(touch(lp + "/shared.conf") && QFile::setPermissions(lp + "/shared.conf", QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadOther),
           "a shared config");
    makeConfigPrivate(lp + "/shared.conf");
    expect(isPrivate(lp + "/shared.conf"), "an existing config becomes private");

    const QString plain = base + "/plain-project";
    expect(readyProjectProfile(plain) == plain + "/hts-cache/winprofile.ini" && isPrivate(plain + "/hts-cache/winprofile.ini"),
           "a new project profile is made, private");
    expect(resetOptionsLog(plain) == QString() && !QFile::exists(plain + "/hts-cache/doit.log"), "no cache, no doit.log");
    expect(touch(plain + "/hts-cache/new.ndx") && touch(plain + "/hts-cache/doit.log"), "a cache and an old doit.log");
    QFile log(plain + "/hts-cache/doit.log");
    expect(log.open(QIODevice::WriteOnly) && log.write("old") == 3, "old options");
    log.close();
    expect(resetOptionsLog(plain) == plain + "/hts-cache/doit.log" && QFileInfo(plain + "/hts-cache/doit.log").size() == 0,
           "a cache empties doit.log");
    expect(markInterrupted(plain, true) && QFile::exists(plain + "/hts-cache/interrupted.lock"), "an interrupted mirror leaves the lock");
    expect(markInterrupted(plain, false) && !QFile::exists(plain + "/hts-cache/interrupted.lock"), "a finished mirror removes it");

    // A linked hts-cache folder is the user's choice, for example another disk.
    const QString moved = base + "/moved";
    const QString cacheLink = base + "/cachelink";
    expect(QDir().mkpath(moved) && QDir().mkpath(cacheLink) && QFile::link(moved, cacheLink + "/hts-cache"), "hts-cache link");
    expect(touch(moved + "/winprofile.ini") && projectProfile(cacheLink) == cacheLink + "/hts-cache/winprofile.ini",
           "a profile in a linked folder is read");
    expect(readyProjectProfile(cacheLink) == cacheLink + "/hts-cache/winprofile.ini" && isPrivate(moved + "/winprofile.ini"), "and saved");
    expect(markInterrupted(cacheLink, true) && QFile::exists(moved + "/interrupted.lock"), "a lock goes there too");

    expect(QFile::link(base + "/made.txt", base + "/trap.whtt"), "dangling .whtt link");
    expect(!writeProjectFile(ProjectRef{base, "trap"}) && !QFile::exists(base + "/made.txt"), "a dangling .whtt makes nothing");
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

    if (failures == 0) {
        std::printf("PASS\n");
    }

    return failures ? 1 : 0;
}
