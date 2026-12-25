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

// Checks the finish text and the Continue offer for each way a mirror can end.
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
}

// Checks the text of each engine reason, and that an unknown one has none.
static void expectReasonTexts()
{
    const struct {
        const char *name;
        int id;
        const char *file;
    } want[] = {
        {"dns", _REASON_DNS, NULL},
        {"connect", _REASON_CONNECT, NULL},
        {"proxy", _REASON_PROXY, NULL},
        {"stopped", _REASON_STOPPED, NULL},
        {"max_size", _REASON_MAX_SIZE, NULL},
        {"max_time", _REASON_MAX_TIME, NULL},
        {"max_links", _REASON_MAX_LINKS, NULL},
        {"warc_lost", _REASON_WARC_LOST, NULL},
        {"aborted", _REASON_ABORTED, NULL},
        {"changes_write", _REASON_WRITE, "hts-changes.json"},
        {"manifest_write", _REASON_WRITE, "hts-manifest.jsonl"},
        {"events_write", _REASON_WRITE, "hts-events.jsonl"},
        {"index_write", _REASON_WRITE, "hts-cache/new.lst"},
        {"cache_write", _REASON_WRITE, "hts-cache/new.zip"},
        {"run_write", _REASON_WRITE, "hts-run.json"},
    };

    for (const auto &w : want) {
        const MirrorReasonText got = mirrorReasonText(w.name);
        const bool sameFile = (got.file == NULL) == (w.file == NULL) && (w.file == NULL || QString(got.file) == w.file);

        if (got.id != w.id || !sameFile) {
            std::printf("FAIL: the reason %s has the wrong text\n", w.name);
            failures++;
        }
    }

    for (const char *name : {"", "unknown", "DNS", "max_link"}) {
        expect(mirrorReasonText(name).id == -1, "an unknown reason has a text");
    }
}

int main()
{
    expectEndTexts();
    expectReasonTexts();

    hts_init();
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
    expect(reason == "connect", "a mirror of a refused port does not give the reason connect");

    QString error;
    expect(runMirror(url, dir.filePath("full"), NULL, NULL, &error, &reason) == MirrorEnd::Complete, "a mirror that ran to the end does not read as complete");
    expect(error.isEmpty(), "a complete mirror has an error message");
    expect(reason.isEmpty(), "a complete mirror has a reason");
    expect(saved(dir.filePath("full"), "p19.html"), "the full mirror missed the last page");

    expect(runMirror(url, dir.filePath("stopped"), NULL, stopAfterTwoFiles) == MirrorEnd::Stopped, "a mirror stopped midway does not read as stopped");
    expect(saved(dir.filePath("stopped"), "p0.html"), "the stopped mirror stopped before any page");
    expect(!saved(dir.filePath("stopped"), "p19.html"), "the stopped mirror ran to the end");

    expect(runMirror(url, dir.filePath("capped"), "-E1", crawlSlowly) == MirrorEnd::Capped, "a mirror that hit its time limit does not read as capped");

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
