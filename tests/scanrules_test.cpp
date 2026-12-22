// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <vector>
#include "scanrules.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static void expectText(const QString &got, const QString &want, const char *what)
{
    if (got != want) {
        std::printf("FAIL: %s: got \"%s\", expected \"%s\"\n", what, qPrintable(got), qPrintable(want));
        failures++;
    }
}

int main()
{
#ifdef HTTRACK_VERSION_NUMBER
    // The split must be the engine's own.
    for (const char *text : {"a b", "  +*.gif\t-*.png\r\n+x\v\f-y ", "", " \n ", "a,b c=d", "\"q r\""}) {
        QStringList engine;
        QByteArray source(text);
        std::vector<char> dest(source.size() + 1);
        char *cur = source.data();

        while (*cur != '\0') {
            expect(hts_scan_token(&cur, dest.data(), dest.size()) != HTS_FALSE, "a token fits");
            if (dest[0] != '\0') {
                engine << QString::fromUtf8(dest.data());
            }
        }

        expect(engineWords(QString::fromUtf8(text)) == engine, text);
    }

#endif

    expect(rulesHoldRule("+*.gif -*.png", "-*.png"), "a whole rule is held");
    expect(!rulesHoldRule("+*.gifx", "+*.gif"), "a rule inside a longer one is not held");
    expect(!rulesHoldRule("-*.gif", "+*.gif"), "the other sign is another rule");

    const QString images = "+*.gif +*.jpg +*.png";
    expect(rulesHoldPreset("+*.png\n+*.gif -*.zip +*.jpg", images), "every rule, in any order and line");
    expect(!rulesHoldPreset("+*.gif +*.png", images), "one rule missing");
    expect(!rulesHoldPreset("+*.gif +*.jpeg +*.png", images), "+*.jpeg is not +*.jpg");
    expect(!rulesHoldPreset("+*.gif +*.jpgx +*.png", images), "+*.jpgx is not +*.jpg");
    expect(!rulesHoldPreset("+*.gif -*.jpg +*.png", images), "-*.jpg is not +*.jpg");
    expect(!rulesHoldPreset("+*.gif", ""), "an empty preset is never held");

    expectText(applyRulePreset("-*.zip  +*.gif +*.gifx\n+*.png +*.jpg\n  -*.exe", images, false),
               "-*.zip +*.gifx\n  -*.exe", "unchecking removes whole rules, keeps the rest as typed");
    expectText(applyRulePreset("-*.zip", images, true), "-*.zip\n" + images, "checking adds the preset on its own line");
    expectText(applyRulePreset("", images, true), images, "checking an empty box");
    expectText(applyRulePreset("+*.gif -*.zip", images, true), "-*.zip\n" + images, "checking does not repeat a rule");
    expectText(applyRulePreset(applyRulePreset("-*.zip", images, true), images, false), "-*.zip", "check then uncheck");

    QStringList rules;
    expect(!rulesForKeywords(9, false, "localhost", rules), "Exclude this link refuses a bare word");
    expect(!rulesForKeywords(9, true, "localhost", rules), "Include this link refuses it too");
    expect(!rulesForKeywords(9, false, "www.example.com/a localhost", rules), "one bad keyword refuses the field");
    expect(rulesForKeywords(9, false, "www.example.com/a", rules) && rules == QStringList({"-www.example.com/a"}), "a link");
    expect(rulesForKeywords(0, true, "gif, png", rules) && rules == QStringList({"+*.gif", "+*.png"}), "two keywords");
    expect(rulesForKeywords(10, false, "", rules) && rules == QStringList({"-*"}), "every link");
    expect(rulesForKeywords(5, true, "example.com", rules) && rules == QStringList({"+*[name].example.com/*"}), "domain");
    expect(!rulesForKeywords(0, true, " , ", rules), "no keyword");
    expect(!rulesForKeywords(11, true, "x", rules), "no such criterion");

#ifdef HTTRACK_VERSION_NUMBER
    expectText(refusedLaunchWord({"https://a.example/", "+*.png", "-*.gif"}), "", "addresses and rules pass");
    expectText(refusedLaunchWord({"https://a.example/", "--no-such-option"}), "--no-such-option", "an unknown option");
    expectText(refusedLaunchWord({"\"https://a.example/\""}), "\"https://a.example/\"", "a quoted address");
    expectText(refusedLaunchWord({"+*.png", "-"}), "-", "a bare sign");
    expectText(refusedLaunchWord({}), "", "no word");
#endif

    if (failures == 0) {
        std::printf("scanrules: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
