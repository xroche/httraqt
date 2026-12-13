// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <string>
#include <thread>
#include <vector>
#include <QTemporaryDir>
#include "enginelog.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static void testQueue()
{
    EngineLog log;
    QVector<EngineLog::Line> lines;
    QVector<EngineLog::FailedLink> links;

    for (int i = 0; i < EngineLog::capacity + 5; i++) {
        log.addLine(LOG_INFO, std::to_string(i).c_str());
    }

    log.addFailedLink("example.com", "/a.html", "Connect error");
    expect(log.take(lines, links) == 5, "the cap dropped the wrong number of lines");
    expect(lines.size() == EngineLog::capacity, "the cap kept the wrong number of lines");
    expect(lines.size() > 0 && lines.first().text == "5", "the cap dropped the newest lines");
    expect(links.size() == 1 && links.first().url == "example.com/a.html", "the failed link lost its URL");
    expect(log.take(lines, links) == 0 && lines.isEmpty() && links.isEmpty(), "take() left lines behind");

    log.addLine(LOG_ERROR, NULL);
    log.clear();
    expect(log.take(lines, links) == 0 && lines.isEmpty(), "clear() left lines behind");
}

static void testFormat()
{
    expect(EngineLog::format({LOG_ERROR, "x"}) == "Error: x", "an error line lost its prefix");
    expect(EngineLog::format({LOG_TRACE, "x"}) == "Trace: x", "a trace line lost its prefix");
    expect(EngineLog::format({99, "x"}) == "Log: x", "an unknown level broke the prefix");
}

static void testThreads()
{
    EngineLog log;
    std::vector<std::thread> threads;

    for (int t = 0; t < 4; t++) {
        threads.emplace_back([&log]() {
            for (int i = 0; i < 300; i++) {
                log.addLine(LOG_INFO, "line");
            }
        });
    }

    for (std::thread &t : threads) {
        t.join();
    }

    QVector<EngineLog::Line> lines;
    QVector<EngineLog::FailedLink> links;
    expect(log.take(lines, links) == 0 && lines.size() == 1200, "lines from several threads were lost");
}

#ifdef HTTRACK_VERSION_NUMBER
// Nothing listens on port 1, so the connection fails.
static void testHooks()
{
    QTemporaryDir dir;
    EngineLog log;
    httrackp *opt = hts_create_opt();
    installEngineLogHooks(opt, &log);

    const std::string out = dir.path().toStdString();
    const char *argv[] = {"enginelog_test", "http://127.0.0.1:1/", "-O", out.c_str(), "-q", "-Q", "-c1", "-R0", NULL};
    (void) hts_main2(8, (char **) argv, opt);
    hts_free_opt(opt);

    QVector<EngineLog::Line> lines;
    QVector<EngineLog::FailedLink> links;
    (void) log.take(lines, links);

    bool error = false;

    for (const EngineLog::Line &line : lines) {
        error = error || (line.level == LOG_ERROR && line.text.contains("127.0.0.1:1"));
    }

    expect(error, "the log hook missed the connection error");
    expect(links.size() == 1, "the linkfailed hook did not fire once");
    expect(links.size() == 1 && links.first().url == "127.0.0.1:1/", "the failed link has the wrong URL");
    expect(links.size() == 1 && !links.first().reason.isEmpty(), "the failed link has no reason");
}
#endif

int main()
{
    testQueue();
    testFormat();
    testThreads();
#ifdef HTTRACK_VERSION_NUMBER
    hts_init();
    testHooks();
#endif
    return failures != 0;
}
