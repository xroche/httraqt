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

static bool names(const std::optional<ProjectRef> &p, const QString &base, const QString &name)
{
    return p && p->baseDir == base && p->name == name;
}

int main()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "temporary folder");
    const QString base = QFileInfo(tmp.path()).canonicalFilePath();
    const QString proj = base + "/site";

    expect(names(projectFromPath(base + "/site.whtt"), base, "site"), "a .whtt names the folder beside it");
    expect(names(projectFromPath(base + "/site.WHTT"), base, "site"), "the extension ignores case");
    expect(names(projectFromPath(proj + "/hts-cache/winprofile.ini"), base, "site"), "winprofile.ini names its project");
    expect(names(projectFromPath(proj + "/linprofile.ini"), base, "site"), "linprofile.ini names its project");
    expect(!projectFromPath(proj + "/winprofile.ini"), "winprofile.ini outside hts-cache");
    expect(!projectFromPath(base + "/notes.txt"), "another file");
    expect(!projectFromPath(base + "/.whtt"), "a .whtt with no name");
    expect(!projectFromPath(""), "empty path");
    expect(!projectFromPath("/"), "the root");

    expect(!projectFromPath(proj), "a folder that does not exist");
    expect(QDir().mkpath(proj + "/hts-cache"), "mkpath");
    expect(names(projectFromPath(proj + "/"), base, "site"), "a project folder");
    expect(isProjectDir(ProjectRef{base, "site"}), "hts-cache makes a project");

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

    QStringList recent = addRecentProject({}, "a", 4);
    recent = addRecentProject(recent, "b", 4);
    recent = addRecentProject(recent, "a", 4);
    expect(recent == QStringList({"a", "b"}), "a repeated project moves to the front");
    for (const char *p : {"c", "d", "e"}) {
        recent = addRecentProject(recent, p, 4);
    }
    expect(recent == QStringList({"e", "d", "c", "a"}), "the oldest drops past the maximum");

    if (failures == 0) {
        std::printf("PASS\n");
    }

    return failures ? 1 : 0;
}
