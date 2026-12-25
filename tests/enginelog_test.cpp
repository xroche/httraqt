// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <atomic>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
#include <QTemporaryDir>
#include "enginelog.h"

#include <htsdefines.h>
#include <htsnet.h>
#include <htsopt.h>

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static void testCap()
{
    EngineLog log;

    for (int i = 0; i < EngineLog::capacity + 5; i++) {
        log.addLine(LOG_WARNING, std::to_string(i).c_str());
        log.addFailedLink("example.com", ("/" + std::to_string(i)).c_str(), "Connect error");
    }

    EngineLog::Batch batch = log.take();
    expect(batch.lines.size() == EngineLog::capacity, "the cap kept the wrong number of lines");
    expect(batch.lines.first().text == "5" && batch.lines.last().text == QString::number(EngineLog::capacity + 4),
           "the cap kept other lines than the newest");
    expect(batch.lines.first().level == LOG_WARNING, "a line lost its level");
    expect(batch.failed.size() == EngineLog::capacity, "the cap kept the wrong number of failed links");
    expect(batch.failed.first().url == "example.com/5" && batch.failed.first().reason == "Connect error",
           "the cap kept other failed links than the newest, or lost their URL or reason");

    batch = log.take();
    expect(batch.lines.isEmpty() && batch.failed.isEmpty(), "a second take() returned the same entries again");
}

static void testSummary()
{
    EngineLog log;

    for (int i = 0; i < EngineLog::failedShown + 2; i++) {
        log.addFailedLink("example.com", ("/" + std::to_string(i)).c_str(), "Not Found");
    }

    (void) log.take();
    EngineLog::FailedSummary summary = log.failedSummary();
    expect(summary.count == EngineLog::failedShown + 2, "take() changed the count of failed links");
    expect(summary.first.size() == EngineLog::failedShown && summary.first.first().url == "example.com/0"
           && summary.first.last().url == "example.com/4" && summary.first.first().reason == "Not Found",
           "the summary does not keep the first five failed links");

    log.resetFailedSummary();
    summary = log.failedSummary();
    expect(summary.count == 0 && summary.first.isEmpty(), "a reset kept the failed links of the last mirror");
}

static void testFormat()
{
    const struct {
        int level;
        const char *text;
    } cases[] = {
        {-1, "Log: x"}, {LOG_PANIC, "Panic: x"}, {LOG_ERROR, "Error: x"}, {LOG_WARNING, "Warning: x"},
        {LOG_NOTICE, "Info: x"}, {LOG_INFO, "Info: x"}, {LOG_DEBUG, "Debug: x"}, {LOG_TRACE, "Trace: x"},
        {LOG_TRACE + 1, "Log: x"},
    };

    for (const auto &c : cases) {
        expect(EngineLog::format({c.level, "x"}) == c.text, c.text);
    }
}

// Writers add while a reader takes, so every lock is exercised.
static void testThreads()
{
    EngineLog log;
    std::atomic<bool> done(false);
    int lines = 0, failed = 0;

    std::thread reader([&]() {
        bool last = false;

        while (!last) {
            last = done;
            const EngineLog::Batch batch = log.take();
            lines += batch.lines.size();
            failed += batch.failed.size();
        }
    });

    std::vector<std::thread> writers;

    for (int t = 0; t < 4; t++) {
        writers.emplace_back([&log, t]() {
            for (int i = 0; i < 300; i++) {
                if (t % 2 == 0) {
                    log.addLine(LOG_INFO, "line");
                } else {
                    log.addFailedLink("example.com", "/", "reason");
                }
            }
        });
    }

    for (std::thread &t : writers) {
        t.join();
    }

    done = true;
    reader.join();
    expect(lines == 600 && failed == 600, "entries from several threads were lost");
}

// Nothing listens on port 1, so the connection fails. The path carries the token of a header the engine masks.
static void testHooks()
{
    QTemporaryDir dir;
    EngineLog log;
    httrackp *opt = hts_create_opt();
    installEngineLogHooks(opt, &log);

    const std::string out = dir.path().toStdString();
    const char *argv[] = {"enginelog_test", "http://127.0.0.1:1/s3cretpw.html", "-O", out.c_str(), "-q", "-Q", "-c1",
                          "-R0", "-%X", "Authorization: Bearer s3cretpw"
                         };
    (void) hts_main2(sizeof(argv) / sizeof(argv[0]), (char **) argv, opt);
    hts_free_opt(opt);

    const EngineLog::Batch batch = log.take();
    bool error = false;

    for (const EngineLog::Line &line : batch.lines) {
        error = error || (line.level == LOG_ERROR && line.text.contains("127.0.0.1:1"));
    }

    expect(error, "the log hook missed the connection error");
    expect(batch.failed.size() == 1, "the linkfailed hook did not fire once");

    if (batch.failed.size() == 1) {
        const EngineLog::FailedLink &link = batch.failed.first();
        expect(link.url == "127.0.0.1:1/***.html", "the failed link has the wrong URL, or shows the token");
        expect(!link.reason.isEmpty(), "the failed link has no reason");
    }
}

// A link failing after a stop request is the stop's cut, not a failure to list.
static void testStopCut()
{
    EngineLog log;
    httrackp *opt = hts_create_opt();
    hts_log_off(opt);
    installEngineLogHooks(opt, &log);
    const auto &hook = opt->callbacks_fun->linkfailed;
    hook.fun(hook.carg, opt, "example.com", "/before.html", STATUSCODE_CONNERROR, "Connect error");
    hts_request_stop(opt, HTS_FALSE);
    hook.fun(hook.carg, opt, "example.com", "/after.html", STATUSCODE_CONNERROR, "Cancelled");
    hts_free_opt(opt);

    const EngineLog::Batch batch = log.take();
    expect(batch.failed.size() == 1 && batch.failed.first().url == "example.com/before.html",
           "a link cut by a stop request was listed as failed");
}

int main()
{
    testCap();
    testSummary();
    testFormat();
    testThreads();
    hts_init();
#ifdef _WIN32
    expect(hts_winsock_start(), "Winsock does not start"); // or the hook test sees a socket error, not a refused connect
#endif
    testHooks();
    testStopCut();
    return failures != 0;
}
