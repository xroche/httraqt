// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "mirrorend.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

#ifdef HTTRACK_VERSION_NUMBER
// The engine's verdict on @p opt, which must not depend on the Stop hint.
static MirrorEnd verdict(httrackp *opt)
{
    const MirrorEnd end = mirrorEnd(opt, false);
    expect(mirrorEnd(opt, true) == end, "the verdict follows the Stop hint");
    return end;
}

static int stopAfterTwoFiles(t_hts_callbackarg *, httrackp *opt, lien_back *, int, int, int, int, int, hts_stat_struct *stats)
{
    if (stats != NULL && stats->stat_files >= 2) {
        hts_request_stop(opt, HTS_TRUE);
    }

    return 1;
}

// Slows the crawl so that -E1 ends it.
static int crawlSlowly(t_hts_callbackarg *, httrackp *, lien_back *, int, int, int, int, int, hts_stat_struct *)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    return 1;
}

// Mirrors @p url into @p out with the extra argument @p extra, if any, and returns the verdict.
static MirrorEnd runMirror(const std::string &url, const QString &out, const char *extra, t_hts_htmlcheck_loop loop)
{
    httrackp *opt = hts_create_opt();

    if (loop != NULL) {
        CHAIN_FUNCTION(opt, loop, loop, NULL);
    }

    const std::string path = out.toStdString();
    const char *argv[] = {"mirrorend_test", url.c_str(), "-O", path.c_str(), "-q", "-Q", "-c1", extra, NULL};
    (void) hts_main2(extra != NULL ? 8 : 7, (char **) argv, opt);

    const MirrorEnd end = verdict(opt);
    hts_free_opt(opt);
    return end;
}
#endif

int main()
{
#ifndef HTTRACK_VERSION_NUMBER
    // httrack 3.52.0 only knows whether Stop was pressed.
    expect(mirrorEnd(NULL, true) == MirrorEnd::Stopped, "a Stop press reads as stopped");
    expect(mirrorEnd(NULL, false) == MirrorEnd::Complete, "no Stop press reads as complete");
    return failures != 0;
#else
    hts_init();
    QTemporaryDir dir;
    const QString site = dir.filePath("site");
    QDir().mkpath(site);

    for (int i = 0; i < 20; i++) {
        QFile page(site + QString("/p%1.html").arg(i));
        page.open(QIODevice::WriteOnly);

        if (i < 19) {
            page.write(QString("<a href=\"p%1.html\">next</a>\n").arg(i + 1).toUtf8());
        }
    }

    const std::string url = "file://" + site.toStdString() + "/p0.html";
    const QString mirrored = "/file" + site; // where a file:// mirror puts the pages

    expect(verdict(NULL) == MirrorEnd::Failed, "a NULL opt");

    httrackp *fresh = hts_create_opt();
    expect(verdict(fresh) == MirrorEnd::Failed, "an opt that never ran a mirror");
    hts_free_opt(fresh);

    expect(runMirror(url, dir.filePath("full"), NULL, NULL) == MirrorEnd::Complete, "a mirror that ran to the end");
    expect(QFile::exists(dir.filePath("full") + mirrored + "/p19.html"), "the full mirror missed the last page");

    expect(runMirror(url, dir.filePath("stopped"), NULL, stopAfterTwoFiles) == MirrorEnd::Stopped, "a mirror stopped midway");
    expect(QFile::exists(dir.filePath("stopped") + mirrored + "/p0.html"), "the stopped mirror stopped before any page");
    expect(!QFile::exists(dir.filePath("stopped") + mirrored + "/p19.html"), "the stopped mirror ran to the end");

    expect(runMirror(url, dir.filePath("capped"), "-E1", crawlSlowly) == MirrorEnd::Capped, "a mirror that hit its time limit");

    expect(runMirror(url, dir.filePath("gaveup"), "-#L3", NULL) == MirrorEnd::Failed, "a mirror that hit its link limit");

    // An update that gets nothing restores the previous mirror.
    QDir(site).removeRecursively();
    expect(runMirror(url, dir.filePath("full"), "--update", NULL) == MirrorEnd::RolledBack, "an update of a vanished site");

    return failures != 0;
#endif
}
