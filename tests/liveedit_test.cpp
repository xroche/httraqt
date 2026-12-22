// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <htsopt.h>
#include "liveedit.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// Returns the rules hts_setfilters() queued on OPT.
static QStringList queuedRules(const httrackp *opt)
{
    QStringList rules;

    for (char **r = opt->live_filters_set; r != nullptr && *r != nullptr; r++) {
        rules << QString::fromUtf8(*r);
    }

    return rules;
}

int main()
{
    expect(refusedLiveRule("+*.gif\n-*.zip  -mime:video/*") == "", "good rules pass");
    expect(refusedLiveRule("+*.gif foo -*.zip") == "foo", "a word with no sign");
    expect(refusedLiveRule("+*.gif -") == "-", "a bare sign");
    expect(refusedLiveRule(" \n ") == "", "an empty box");

    httrackp *opt = hts_create_opt();
    expect(setLiveScanRules(opt, "+*.gif\n-*.zip"), "rules are queued");
    expect(queuedRules(opt) == QStringList({"+*.gif", "-*.zip"}), "one rule per word, in order");
    expect(!setLiveScanRules(opt, "+*.png foo"), "a bad rule refuses the box");
    expect(queuedRules(opt) == QStringList({"+*.gif", "-*.zip"}), "a refused box changes nothing");
    expect(setLiveScanRules(opt, ""), "an empty box is queued");
    expect(opt->live_filters_set != nullptr && queuedRules(opt).isEmpty(), "an empty box removes every rule");
    hts_free_opt(opt);

#ifdef HTTRACK_VERSION_NUMBER
    QStringList sent;
    auto engine = [&sent](const QString & arg) {
        sent << arg;
        return arg == "-x" ? HTS_LIVE_BAD_VALUE : arg == "-c9" ? HTS_LIVE_CLAMPED : HTS_LIVE_OK;
    };
    QStringList applied = {"-c4", "-A1"};
    LiveReport report = sendChangedOptions(applied, {"-c9", "-A1", "-x"}, engine);
    expect(sent == QStringList({"-c9", "-x"}), "only changed options are sent");
    expect(report.lowered == QStringList({"-c9"}) && report.refused == QStringList({"-x"}), "lowered and refused are told");
    expect(applied == QStringList({"-c9", "-A1", ""}), "a refused option is not marked applied");

    sent.clear();
    report = sendChangedOptions(applied, {"-c9", "-A1", "-x"}, engine);
    expect(sent == QStringList({"-x"}), "a refused option is sent again");
    expect(report.lowered.isEmpty(), "a lowered option is told once");
#endif

    if (failures == 0) {
        std::printf("liveedit: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
