// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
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

// Does every help target the app opens name a shipped page and an anchor in it?
static void checkTargets(const QString &htmlDir)
{
    for (const QString &target : helpTargets()) {
        const QString file = target.section('#', 0, 0);
        QString anchor = target.section('#', 1);
        QFile page(htmlDir + "/" + file);

        if (!page.open(QIODevice::ReadOnly)) {
            expect(false, qPrintable(target + ": no such page"));
            continue;
        }

        const QString html = QString::fromUtf8(page.readAll());

        // guide.js reads "#qt/opt-links" as the HTTraQt view of id "opt-links", and "#qt" as the view alone.
        if (file == "guide.html" && anchor.section('/', 0, 0) == QString(helpGuidePage).section('#', 1)) {
            anchor = anchor.section('/', 1);
        }

        const QRegularExpression id("(?<![\\w-])(id|name)=\"" + QRegularExpression::escape(anchor) + "\"");
        expect(anchor.isEmpty() || html.contains(id), qPrintable(target + ": no such anchor"));
    }
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        expect(helpTargets().size() > 3, "help targets listed");
        checkTargets(QString::fromLocal8Bit(argv[1]));
        std::printf("help anchors: %s\n", failures == 0 ? "all found" : "FAILED");
        return failures == 0 ? 0 : 1;
    }

    QTemporaryDir tmp;
    expect(tmp.isValid(), "temporary folder");
#ifdef _WIN32
    const QString appDir = tmp.path() + "/HTTraQt";
    const QString packagedHelp = appDir + "/html";
    const QString packagedLang = appDir + "/lang";
#else
    const QString appDir = tmp.path() + "/HTTraQt.app/Contents/MacOS";
    const QString packagedHelp = appDir + "/../Resources/help";
    const QString packagedLang = appDir + "/../Resources/engine-lang";
#endif

    const QStringList help = helpRoots(appDir);
    expect(help.indexOf(packagedHelp) == 0, "the packaged help comes first");
    const QStringList lang = langRoots(appDir);
    expect(lang.indexOf(packagedLang) == 0, "the packaged catalogs come first");
#ifdef HTTRAQT_ENGINE_HTMLDIR
    expect(help.indexOf(HTTRAQT_ENGINE_HTMLDIR) == 1, "then the engine's htmldir");
    expect(help.size() == 2, "no other help folder");
#endif
#ifdef HTTRAQT_ENGINE_LANGDIR
    expect(lang.indexOf(HTTRAQT_ENGINE_LANGDIR) == 1, "then the engine's langdir");
    expect(lang.size() == 2, "no other catalog folder");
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

    const QString work = tmp.path() + "/sites";
    expect(QDir().mkpath(work + "/proj"), "mkpath sites/proj");
    expect(browseIndex(work).isEmpty(), "nothing to browse yet");
    QFile own(work + "/proj/index.html");
    expect(own.open(QIODevice::WriteOnly), "write the project index");
    own.close();
    expect(browseIndex(work).isEmpty(), "a project index is not the top index");
    QFile top(work + "/index.html");
    expect(top.open(QIODevice::WriteOnly), "write the top index");
    top.close();
    expect(browseIndex(work) == work + "/index.html", "the top index");
    expect(browseIndex(work + "/") == work + "/index.html", "a base path ending with a slash");

    const QUrl step = guideUrl(dirs, "step-done");
    expect(QFileInfo(step.toLocalFile()) == QFileInfo(second + "/guide.html") && step.fragment() == "qt/step-done",
           "a guide section opens in its HTTraQt view");
    const char *const steps[] = {"step-start", "step-project", "step-address", "step-ready", "step-run", "step-done"};
    for (int page = 0; page < 6; ++page) {
        expect(wizardHelpTopic(page) == steps[page], steps[page]);
    }
    expect(wizardHelpTopic(-1).isEmpty() && wizardHelpTopic(6).isEmpty(), "no topic past the wizard pages");

    if (failures == 0) {
        std::printf("resourcedirs: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
