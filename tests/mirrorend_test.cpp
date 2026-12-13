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

static int stopOnLoop(t_hts_callbackarg *, httrackp *opt, lien_back *, int, int, int, int, int, hts_stat_struct *)
{
    hts_request_stop(opt, HTS_TRUE);
    return 1;
}

// Mirrors @p site into @p out, and stops it from the loop hook if @p stop.
// The Stop hint given to mirrorCompleted() is the opposite, so only the engine's verdict can pass.
static bool runMirror(const QString &site, const QString &out, bool stop)
{
    httrackp *opt = hts_create_opt();

    if (stop) {
        CHAIN_FUNCTION(opt, loop, stopOnLoop, NULL);
    }

    const std::string url = "file://" + site.toStdString() + "/index.html";
    const std::string path = out.toStdString();
    const char *argv[] = {"mirrorend_test", url.c_str(), "-O", path.c_str(), "-q", "-Q", NULL};
    (void) hts_main2(6, (char **) argv, opt);

    while (!hts_wait_stopped(opt, 1000)) {
    }

    const bool completed = mirrorCompleted(opt, !stop);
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
        QFile page(site + (i == 0 ? QString("/index.html") : QString("/p%1.html").arg(i)));
        page.open(QIODevice::WriteOnly);
        page.write(QString("<a href=\"%1\">next</a>\n").arg(i == 19 ? QString("index.html") : QString("p%1.html").arg(i + 1)).toUtf8());
    }

    const QString last = "/file" + site + "/p19.html"; // where a file:// mirror puts the last page
    httrackp *fresh = hts_create_opt();

    if (mirrorCompleted(fresh, false)) {
        std::printf("FAIL: an opt that never ran a mirror reads as complete\n");
        failures++;
    }

    hts_free_opt(fresh);

    if (!runMirror(site, dir.filePath("full"), false) || !QFile::exists(dir.filePath("full") + last)) {
        std::printf("FAIL: a mirror that ran to the end reads as stopped\n");
        failures++;
    }

    if (runMirror(site, dir.filePath("stopped"), true) || QFile::exists(dir.filePath("stopped") + last)) {
        std::printf("FAIL: a stopped mirror reads as complete\n");
        failures++;
    }

    return failures != 0;
#endif
}
