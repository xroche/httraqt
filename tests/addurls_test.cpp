// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <cstring>
#include <optional>
#include <QCoreApplication>
#include "addurls.h"
#include "htsopt.h"

static int failures = 0;

static void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// Runs one add and returns its result. TAKE runs on resume and plays the engine.
static std::optional<AddUrlsResult> run(httrackp **opt, const QStringList &urls, const std::function<void()> &take)
{
    std::optional<AddUrlsResult> res;
    addUrlsToMirror(QCoreApplication::instance(), [opt]() {
        return *opt;
    }, urls, take, [&res](AddUrlsResult r) {
        res = r;
        QCoreApplication::quit();
    }, /*tries=*/5, /*intervalMs=*/1);

    if (!res) {
        QCoreApplication::exec();
    }

    return res;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    hts_init();
    httrackp *opt = hts_create_opt();
    httrackp *gone = NULL;
    bool resumed = false;

    check(run(&gone, {"http://a/"}, [&resumed]() {
        resumed = true;
    }) == AddUrlsResult::Refused && !resumed, "no mirror refuses without resuming");

    check(run(&opt, {}, []() {}) == AddUrlsResult::Refused, "nothing to add refuses");

    char first[] = "http://pending/";
    char *pending[] = {first, NULL};
    check(hts_addurl(opt, pending) && run(&opt, {"http://b/"}, []() {}) == AddUrlsResult::Refused,
          "an add waits for the engine to take an earlier list");
    check(opt->state._hts_addurl != NULL && strcmp(opt->state._hts_addurl[0], "http://pending/") == 0
          && opt->state._hts_addurl[1] == NULL, "a refused add leaves the earlier list alone");
    (void) hts_resetaddurl(opt);

    auto engineTakes = [opt]() {
        char **l = opt->state._hts_addurl;
        check(l != NULL && strcmp(l[0], "http://a/") == 0 && strcmp(l[1], "file:///t%C3%A9") == 0 && l[2] == NULL,
              "the engine gets each URL, in order");
        (void) hts_resetaddurl(opt);
    };
    check(run(&opt, {"http://a/", "file:///t%C3%A9"}, engineTakes) == AddUrlsResult::Added, "taken URLs are added");

    // The engine takes the list at the third check.
    int checks = 0;
    std::optional<AddUrlsResult> late;
    addUrlsToMirror(QCoreApplication::instance(), [opt, &checks]() {
        if (++checks == 3) {
            (void) hts_resetaddurl(opt);
        }

        return opt;
    }, {"http://a/\u00e9"}, [opt]() {
        char **l = opt->state._hts_addurl;
        check(l != NULL && strcmp(l[0], "http://a/\xc3\xa9") == 0, "the engine gets UTF-8");
    }, [&late](AddUrlsResult r) {
        late = r;
        QCoreApplication::quit();
    }, /*tries=*/5, /*intervalMs=*/1);
    QCoreApplication::exec();
    check(late == AddUrlsResult::Added && checks == 3, "the wait outlasts checks the engine does not answer");

    check(run(&opt, {"http://a/"}, []() {}) == AddUrlsResult::TimedOut, "URLs nobody takes time out");
    check(opt->state._hts_addurl == NULL, "timed-out URLs are withdrawn");

    httrackp *ending = opt;
    check(run(&ending, {"http://a/"}, [&ending]() {
        ending = NULL;
    }) == AddUrlsResult::Refused, "a mirror that ends while waiting refuses");

    hts_free_opt(opt);
    return failures != 0;
}
