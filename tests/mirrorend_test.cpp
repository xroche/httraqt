// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <string>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "mirrorend.h"

#ifdef HTTRACK_VERSION_NUMBER
static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// The engine's verdict on @p opt, which must not depend on the Stop hint.
static bool verdict(httrackp *opt)
{
    const bool completed = mirrorCompleted(opt, false);
    expect(mirrorCompleted(opt, true) == completed, "the verdict follows the Stop hint");
    return completed;
}

static int stopAfterTwoFiles(t_hts_callbackarg *, httrackp *opt, lien_back *, int, int, int, int, int, hts_stat_struct *stats)
{
    if (stats != NULL && stats->stat_files >= 2) {
        hts_request_stop(opt, HTS_TRUE);
    }

    return 1;
}

// Mirrors @p url into @p out with the extra argument @p extra, if any, and returns the verdict.
static bool runMirror(const std::string &url, const QString &out, const char *extra, bool stopMidway)
{
    httrackp *opt = hts_create_opt();

    if (stopMidway) {
        CHAIN_FUNCTION(opt, loop, stopAfterTwoFiles, NULL);
    }

    const std::string path = out.toStdString();
    const char *argv[] = {"mirrorend_test", url.c_str(), "-O", path.c_str(), "-q", "-Q", "-c1", extra, NULL};
    (void) hts_main2(extra != NULL ? 8 : 7, (char **) argv, opt);

    const bool completed = verdict(opt);
    hts_free_opt(opt);
    return completed;
}
#endif

int main()
{
#ifndef HTTRACK_VERSION_NUMBER
    return 77; // httrack 3.52.0 has no hts_mirror_completed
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

    expect(!verdict(NULL), "a NULL opt reads as complete");

    httrackp *fresh = hts_create_opt();
    expect(!verdict(fresh), "an opt that never ran a mirror reads as complete");
    hts_free_opt(fresh);

    expect(runMirror(url, dir.filePath("full"), NULL, false), "a mirror that ran to the end reads as stopped");
    expect(QFile::exists(dir.filePath("full") + mirrored + "/p19.html"), "the full mirror missed the last page");

    expect(!runMirror(url, dir.filePath("stopped"), NULL, true), "a mirror stopped midway reads as complete");
    expect(QFile::exists(dir.filePath("stopped") + mirrored + "/p0.html"), "the stopped mirror stopped before any page");
    expect(!QFile::exists(dir.filePath("stopped") + mirrored + "/p19.html"), "the stopped mirror ran to the end");

    expect(!runMirror(url, dir.filePath("gaveup"), "-#L3", false), "a mirror that hit its link limit reads as complete");

    return failures != 0;
#endif
}
