// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QTemporaryDir>
#include <QUrl>
#include <htsnet.h>
#include "mirrorend.h"
#include "translator.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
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
// @p error and @p reason, if not NULL, receive the engine's message and reason name.
static MirrorEnd runMirror(const std::string &url, const QString &out, const char *extra, t_hts_htmlcheck_loop loop,
                           QString *error = NULL, QString *reason = NULL)
{
    httrackp *opt = hts_create_opt();

    if (loop != NULL) {
        CHAIN_FUNCTION(opt, loop, loop, NULL);
    }

    const std::string path = out.toStdString();
    const char *argv[] = {"mirrorend_test", url.c_str(), "-O", path.c_str(), "-q", "-Q", "-c1", extra, NULL};
    (void) hts_main2(extra != NULL ? 8 : 7, (char **) argv, opt);

    const MirrorEnd end = readMirrorEnd(opt);

    if (error != NULL) {
        *error = readMirrorError(opt);
    }

    if (reason != NULL) {
        *reason = readMirrorReason(opt);
    }

    hts_free_opt(opt);
    return end;
}

// Did the mirror in @p root save @p name? Its folder differs per OS.
static bool saved(const QString &root, const QString &name)
{
    QDirIterator it(root, QStringList() << name, QDir::Files, QDirIterator::Subdirectories);
    return it.hasNext();
}

// Checks the finish text, the title and the Continue offer for each way a mirror can end.
static void expectEndTexts()
{
    expect(mirrorEndTextId(MirrorEnd::Complete) == _F22, "complete has the wrong text");
    expect(mirrorEndTextId(MirrorEnd::Capped) == _MIRROR_CAPPED, "capped has the wrong text");
    expect(mirrorEndTextId(MirrorEnd::Stopped) == _MIRROR_STOPPED, "stopped has the wrong text");
    expect(mirrorEndTextId(MirrorEnd::RolledBack) == _MIRROR_ROLLED_BACK, "rolled back has the wrong text");
    expect(mirrorEndTextId(MirrorEnd::Failed) == _MIRROR_FAILED, "failed has the wrong text");

    for (MirrorEnd end : {MirrorEnd::Complete, MirrorEnd::Capped, MirrorEnd::RolledBack, MirrorEnd::Failed}) {
        expect(!mirrorEndResumable(end), "only a stopped mirror offers Continue");
    }

    expect(mirrorEndResumable(MirrorEnd::Stopped), "a stopped mirror does not offer Continue");

    expect(mirrorEndTitleId(MirrorEnd::Complete) == _MIRROR_FINISHED, "a complete mirror's title does not say it finished");

    for (MirrorEnd end : {MirrorEnd::Capped, MirrorEnd::Stopped, MirrorEnd::RolledBack, MirrorEnd::Failed}) {
        expect(mirrorEndTitleId(end) == mirrorEndTextId(end), "an unfinished mirror's title is not its end text");
    }
}

// Checks that each engine reason has its own English text, and that an unknown one has none.
static void expectReasonTexts()
{
    const struct {
        const char *name;
        const char *fragment;
    } want[] = {
        {"dns", "name could not be found"},
        {"connect", "connect to the server"},
        {"proxy", "connect to the proxy"},
        {"stopped", "mirror was stopped"},
        {"max_size", "size limit"},
        {"max_time", "time limit"},
        {"max_links", "maximum number of links"},
        {"warc_lost", "WARC archive"},
        {"aborted", "HTTrack stopped the mirror"},
        {"changes_write", "file hts-changes.json could"},
        {"manifest_write", "file hts-manifest.jsonl could"},
        {"events_write", "file hts-events.jsonl could"},
        {"index_write", "file hts-cache/new.lst could"},
        {"cache_write", "cache in the hts-cache folder"},
        {"run_write", "file hts-run.json could"},
    };

    for (const auto &w : want) {
        if (!mirrorReasonText(w.name).contains(w.fragment)) {
            std::printf("FAIL: the reason %s does not say \"%s\"\n", w.name, w.fragment);
            failures++;
        }
    }

    for (const char *name : {"", "unknown", "DNS", "max_link"}) {
        expect(mirrorReasonText(name).isEmpty(), "an unknown reason has a text");
    }
}

int main()
{
    expectEndTexts();
    expectReasonTexts();

    hts_init();
#ifdef _WIN32
    expect(hts_winsock_start(), "Winsock does not start"); // the engine leaves Winsock to its caller
#endif
    QTemporaryDir dir;
    const QString site = dir.filePath("site");
    QDir().mkpath(site);

    for (int i = 0; i < 20; i++) {
        QFile page(site + QString("/p%1.html").arg(i));
        expect(page.open(QIODevice::WriteOnly), "write a site page");

        if (i < 19) {
            page.write(QString("<a href=\"p%1.html\">next</a>\n").arg(i + 1).toUtf8());
        }
    }

    const std::string url = QUrl::fromLocalFile(site + "/p0.html").toString().toStdString();

    expect(readMirrorEnd(NULL) == MirrorEnd::Failed, "a NULL opt does not read as failed");

    httrackp *fresh = hts_create_opt();
    expect(readMirrorEnd(fresh) == MirrorEnd::Failed, "an opt that never ran a mirror does not read as failed");
    hts_free_opt(fresh);

    expect(readMirrorError(NULL).isEmpty(), "a NULL opt has an error message");
    expect(readMirrorReason(NULL).isEmpty(), "a NULL opt has a reason");

    QString reason;
    expect(runMirror("http://no-such-host.invalid/", dir.filePath("dns"), NULL, NULL, NULL, &reason) == MirrorEnd::RolledBack,
           "a mirror of an unknown host does not read as rolled back");
    expect(reason == "dns", "a mirror of an unknown host does not give the reason dns");

    // Nothing listens on port 1.
    expect(runMirror("http://127.0.0.1:1/", dir.filePath("refused"), NULL, NULL, NULL, &reason) == MirrorEnd::RolledBack,
           "a mirror of a refused port does not read as rolled back");
    expect(reason == "connect", qPrintable(QString("a mirror of a refused port gives the reason \"%1\", not connect").arg(reason)));

    QString error;
    expect(runMirror(url, dir.filePath("full"), NULL, NULL, &error, &reason) == MirrorEnd::Complete, "a mirror that ran to the end does not read as complete");
    expect(error.isEmpty(), "a complete mirror has an error message");
    expect(reason.isEmpty(), "a complete mirror has a reason");
    expect(saved(dir.filePath("full"), "p19.html"), "the full mirror missed the last page");

    expect(runMirror(url, dir.filePath("stopped"), NULL, stopAfterTwoFiles) == MirrorEnd::Stopped, "a mirror stopped midway does not read as stopped");
    expect(saved(dir.filePath("stopped"), "p0.html"), "the stopped mirror stopped before any page");
    expect(!saved(dir.filePath("stopped"), "p19.html"), "the stopped mirror ran to the end");

    expect(runMirror(url, dir.filePath("capped"), "-E1", crawlSlowly, NULL, &reason) == MirrorEnd::Capped, "a mirror that hit its time limit does not read as capped");
    expect(reason == "max_time", "a mirror that hit its time limit does not give the reason max_time");

    expect(runMirror(url, dir.filePath("gaveup"), "-#L3", NULL, &error, &reason) == MirrorEnd::Failed, "a mirror that hit its link limit does not read as failed");
    expect(!error.isEmpty(), "a mirror that hit its link limit has no error message");
    expect(reason == "max_links", "a mirror that hit its link limit does not give the reason max_links");

    // The engine ends this message with a newline.
    expect(runMirror(url, dir.filePath("bogus"), "--bogus", NULL, &error, &reason) == MirrorEnd::Failed, "a mirror with an unknown option does not read as failed");
    expect(reason.isEmpty(), "a mirror with an unknown option has a reason");
    expect(error.contains("bogus") && !error.endsWith('\n'), "an unknown option gives no trimmed error message naming it");

    // An update that gets nothing restores the previous mirror.
    QDir(site).removeRecursively();
    expect(runMirror(url, dir.filePath("full"), "--update", NULL) == MirrorEnd::RolledBack, "an update of a vanished site does not read as rolled back");

    return failures != 0;
}
