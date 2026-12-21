// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include "resourcedirs.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

int main()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "temporary folder");
    const QString contents = tmp.path() + "/HTTraQt.app/Contents";
    const QString macos = contents + "/MacOS";
    const QString resources = macos + "/../Resources";
    expect(QDir().mkpath(macos), "mkpath MacOS");

    const QStringList roots = resourceRoots(macos);
    expect(roots.indexOf(resources) == 0, "the bundle comes first");
    expect(roots.indexOf("/usr/share/httraqt") > 0, "/usr/share is searched");
    expect(roots.indexOf("/usr/local/share/httraqt") > 0, "/usr/local is searched");
    expect(roots.indexOf(macos) == roots.size() - 1, "the executable folder comes last");

    // Search only the two temporary roots, so an httraqt installed on the host cannot interfere.
    const QStringList local = QStringList() << resources << macos;
    expect(QDir().mkpath(macos + "/lang"), "mkpath MacOS/lang");
    expect(QDir(findResourceDir(local, "lang")) == QDir(macos + "/lang"), "lang/ beside the executable");
    expect(findResourceDir(local, "help").isEmpty(), "missing help/ gives an empty string");

    expect(QDir().mkpath(contents + "/Resources/lang"), "mkpath Resources/lang");
    expect(QDir().mkpath(contents + "/Resources/help"), "mkpath Resources/help");
    expect(QDir(findResourceDir(local, "lang")) == QDir(contents + "/Resources/lang"), "lang/ from Resources");
    expect(QDir(findResourceDir(local, "help")) == QDir(contents + "/Resources/help"), "help/ from Resources");
    expect(findResourceDir(local, "lang").endsWith("/"), "the result ends with a slash");

    const QStringList help = helpRoots(macos);
    expect(help.indexOf(contents + "/MacOS/../Resources/help") == 0, "the bundle's help comes first");
#ifdef HTTRAQT_ENGINE_HTMLDIR
    expect(help.indexOf(HTTRAQT_ENGINE_HTMLDIR) == 1, "then the engine's htmldir");
    expect(help.size() == 2, "no other help folder");
#endif

    const QString first = tmp.path() + "/first";
    const QString second = tmp.path() + "/second";
    expect(QDir().mkpath(first + "/guide.html"), "mkpath first/guide.html, a folder");
    expect(QDir().mkpath(second), "mkpath second");
    QFile guide(second + "/guide.html");
    expect(guide.open(QIODevice::WriteOnly), "write second/guide.html");
    guide.close();
    const QStringList dirs = QStringList() << first << second;

    const QUrl found = helpUrl(dirs, "guide.html#win/opt-links");
    expect(found.isLocalFile(), "a local page gives a file URL");
    expect(QFileInfo(found.toLocalFile()) == QFileInfo(second + "/guide.html"), "a folder named like the page is skipped");
    expect(found.fragment() == "win/opt-links", "the anchor is kept");
    expect(!helpUrl(dirs, "guide.html").hasFragment(), "no anchor, no fragment");

    QFile shadow(first + "/index.html");
    expect(shadow.open(QIODevice::WriteOnly), "write first/index.html");
    shadow.close();
    QFile index(second + "/index.html");
    expect(index.open(QIODevice::WriteOnly), "write second/index.html");
    index.close();
    expect(QFileInfo(helpUrl(dirs, "index.html").toLocalFile()) == QFileInfo(first + "/index.html"), "the first root wins");

    expect(helpUrl(dirs, "login.html#webhttrack") == QUrl("https://www.httrack.com/html/login.html#webhttrack"),
           "a missing page opens on www.httrack.com");
    expect(helpUrl(QStringList(), "index.html") == QUrl("https://www.httrack.com/html/index.html"), "no roots at all");

    if (failures == 0) {
        std::printf("resourcedirs: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
