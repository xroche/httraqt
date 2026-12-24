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
    // the rules the launch command line takes from the same box
    expect(scanRulesOf("+*.gif\n-*.zip  -mime:video/*") == QStringList({"+*.gif", "-*.zip", "-mime:video/*"}), "rules, in order");
    expect(scanRulesOf("-*.zip -r6 -localhost +*.png") == QStringList({"-*.zip", "+*.png"}), "options are left out");
    expect(scanRulesOf("+*.gif www.example.com/x") == QStringList({"+*.gif"}), "addresses are left out");
    expect(*scanRulesOf("+*.gif\n-*.zip") == *scanRulesOf("+*.gif -*.zip"), "line breaks change nothing");
    expect(scanRulesOf(" \n ")->isEmpty(), "an empty box");
    expect(scanRulesOf("+*.gif - \"+*.png\"") == QStringList({"+*.gif"}), "rules the engine refuses are left out");

    // the words those rules leave out, as typed
    expect(droppedScanWords("+*.gif -*.zip").isEmpty(), "nothing dropped");
    expect(droppedScanWords("-*.zip -r6 +*.png \"+*.jpg\"") == QStringList({"-r6", "\"+*.jpg\""}), "an option and a quoted rule are dropped");
    expect(droppedScanWords("+*.gif\n\"+é*.png\"") == QStringList({"\"+é*.png\""}), "a dropped word keeps its non-ASCII letters");
    expect(droppedScanWords("-r6 +*.png -r6 javascript:x -A9") == QStringList({"-r6", "-r6", "javascript:x", "-A9"}),
           "every dropped word, repeats and addresses included");
    expect(droppedScanWords("-r6 " + QString(32000, 'a')).isEmpty(), "an unreadable box names no word");
    expect(newDroppedScanWords("+*.gif -r6", "+*.gif -r6 -A9 +*.png") == QStringList({"-A9"}), "only a newly dropped word is new");
    expect(newDroppedScanWords("+*.gif -r6", "+*.gif").isEmpty(), "a removed word is not new");
    expect(newDroppedScanWords("-r6 " + QString(32000, 'a'), "-r6") == QStringList({"-r6"}), "an unreadable box drops nothing");

    // the first rule the running mirror would refuse, as OK names it
    expect(liveRefusedRule("+*.gif", "+*.gif \"+*.jpg\" -") == "\"+*.jpg\"", "a quoted rule is refused, the first one named");
    expect(liveRefusedRule("", "+*.gif www.example.com/") == "www.example.com/", "an address is no rule");
    expect(liveRefusedRule("", "+*.gif -*.zip -mime:video/*").isEmpty(), "good rules pass");
    expect(liveRefusedRule("\"+*.jpg\"", "\"+*.jpg\"").isEmpty(), "an untouched box is not judged");
    expect(liveRefusedRule("", "-r6").isEmpty() && newDroppedScanWords("", "-r6") == QStringList({"-r6"}),
           "an option word passes OK, so only the warning after OK names it");

    httrackp *opt = hts_create_opt();
    expect(setLiveScanRules(opt, {"+*.gif", "-*.zip"}), "rules are queued");
    expect(queuedRules(opt) == QStringList({"+*.gif", "-*.zip"}), "in order");
    expect(!setLiveScanRules(opt, {"+*.png", "-"}), "a bad rule refuses the list");
    expect(queuedRules(opt) == QStringList({"+*.gif", "-*.zip"}), "a refused list changes nothing");
    expect(setLiveScanRules(opt, {}), "an empty list is queued");
    expect(opt->live_filters_set != nullptr && queuedRules(opt).isEmpty(), "an empty list removes every rule");
    hts_free_opt(opt);

    opt = hts_create_opt();
    expect(sendChangedRules(opt, "+*.gif\n-*.zip", "+*.gif -*.zip -r6") && opt->live_filters_set == nullptr, "the same rules are not sent");
    expect(sendChangedRules(opt, "+*.gif", "+*.gif -*.zip") && queuedRules(opt) == QStringList({"+*.gif", "-*.zip"}), "changed rules are sent");
    expect(!scanRulesOf("+*.gif " + QString(32000, 'a')), "the engine cannot read a box past its line limit");
    expect(!sendChangedRules(opt, "+*.gif", "+*.gif " + QString(32000, 'a')), "an unreadable box is refused");
    expect(queuedRules(opt) == QStringList({"+*.gif", "-*.zip"}), "an unreadable box keeps the rules");
    expect(sendChangedRules(opt, "+*.gif " + QString(32000, 'a'), "+*.gif " + QString(32000, 'a')), "an untouched unreadable box is not refused");
    hts_free_opt(opt);

    QStringList sent;
    auto engine = [&sent](const QString & arg) {
        sent << arg;
        return arg == "-x" ? HTS_LIVE_BAD_VALUE : arg == "-c9" ? HTS_LIVE_CLAMPED : arg == "-T5" ? HTS_LIVE_NOT_LIVE : arg == "-q" ? HTS_LIVE_UNKNOWN : HTS_LIVE_OK;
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

    applied = {"-T1"};
    report = sendChangedOptions(applied, {"-T5"}, engine);
    expect(applied == QStringList({"-T1"}) && report.refused.isEmpty(), "with no mirror, an option waits silently for the next OK");

    applied = {"-c4", "-A1"};
    report = sendChangedOptions(applied, {"-c5", "-q"}, engine);
    expect(applied == QStringList({"-c5", "-A1"}), "an accepted option is applied, an unknown one is not");
    expect(report.refused == QStringList({"-q"}) && report.lowered.isEmpty(), "an unknown option is refused");

    if (failures == 0) {
        std::printf("liveedit: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
