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
    // The split must be the engine's own.
    for (const char *text : {"a b", "  +*.gif\t-*.png\r\n+x\v\f-y ", "", " \n ", "a,b c=d", "\"q r\""}) {
        QStringList engine;
        QByteArray source(text);
        std::vector<char> dest(source.size() + 1);
        char *cur = source.data();

        while (*cur != '\0') {
            (void) hts_scan_token(&cur, dest.data(), dest.size()); // dest holds the whole text
            if (dest[0] != '\0') {
                engine << QString::fromUtf8(dest.data());
            }
        }

        expect(engineWords(QString::fromUtf8(text)) == engine, text);
    }

    const QString images = "+*.gif +*.jpg +*.png";
    expect(rulesHoldPreset("+*.png\n+*.gif -*.zip +*.jpg", images), "every rule, in any order and line");
    expect(!rulesHoldPreset("+*.gif +*.png", images), "one rule missing");
    expect(!rulesHoldPreset("+*.gif +*.jpgx +*.png", images), "+*.jpgx is not +*.jpg");
    expect(!rulesHoldPreset("+*.gif -*.jpg +*.png", images), "-*.jpg is not +*.jpg");
    expect(!rulesHoldPreset("+*.gif", ""), "an empty preset is never held");

    expectText(applyRulePreset("-*.zip +*.gif  +*.gifx\t-*.a\n+*.png +*.jpg\n  -*.exe", images, false),
               "-*.zip  +*.gifx\t-*.a\n  -*.exe", "unchecking removes whole rules, keeps the rest as typed");
    expectText(applyRulePreset("-*.zip", images, true), "-*.zip\n" + images, "checking adds the preset on its own line");
    expectText(applyRulePreset("", images, true), images, "checking an empty box");
    expectText(applyRulePreset("+*.gif -*.zip", images, true), "-*.zip\n" + images, "checking does not repeat a rule");
    expectText(applyRulePreset(applyRulePreset("-*.zip", images, true), images, false), "-*.zip", "check then uncheck");
    expectText(addRules("", {"-*.gif"}), "-*.gif", "a rule into an empty box");
    expectText(addRules("+*.gif +*.gifx\n-*.zip", {"-*.gif", "-*.png"}), "-*.gif -*.png +*.gifx\n-*.zip",
               "new rules go first, replacing the same rule with the other sign");

    // WinHTTrack's rules-split.cpp table, one keyword per criterion of the combo box
    const struct {
        int type;
        const char *keyword, *rule;
    } criteria[] = {
        {0, "gif", "*.gif"},
        {1, "blue", "*/*blue*"},
        {2, "bigfile.mov", "*/bigfile.mov"},
        {3, "cgi", "*/*cgi*/*"},
        {4, "cgi-bin", "*/cgi-bin/*"},
        {5, "myweb.com", "*[name].myweb.com/*"},
        {6, "myweb", "*[name].*[name]myweb*[name].*[name]/*"},
        {7, "www.myweb.com", "www.myweb.com/*"},
        {8, "myweb", "*myweb*"},
        {9, "www.test.com/test/myweb.html", "www.test.com/test/myweb.html"},
    };
    QStringList rules;

    for (const auto &c : criteria) {
        expect(rulesForKeywords(c.type, true, c.keyword, rules) && rules == QStringList({QString("+") + c.rule}), c.rule);
    }

    enum { extension = 0, thisLink = 9, everyLink = 10 };
    expect(!rulesForKeywords(thisLink, false, "localhost", rules), "exclude this link: a bare word");
    expect(!rulesForKeywords(thisLink, true, "localhost", rules), "include this link: a bare word");
    expect(!rulesForKeywords(thisLink, false, "www.example.com/a localhost", rules), "this link: one bad keyword refuses all");
    expect(rulesForKeywords(thisLink, false, "www.example.com/a", rules) && rules == QStringList({"-www.example.com/a"}), "this link");
    expect(rulesForKeywords(thisLink, false, "www.x.com/*.html *.gif", rules)
           && rules == QStringList({"-www.x.com/*.html", "-*.gif"}), "this link: a \"*.\" is kept");
    expect(rulesForKeywords(extension, true, "gif, *.png", rules) && rules == QStringList({"+*.gif", "+*.png"}),
           "extension: two keywords, with or without \"*.\"");
    expect(rulesForKeywords(extension, true, "a*.b", rules) && rules == QStringList({"+*.a*.b"}), "extension: only a leading \"*.\" goes");
    expect(rulesForKeywords(everyLink, false, "", rules) && rules == QStringList({"-*"}), "every link");
    expect(!rulesForKeywords(extension, true, " , ", rules), "extension: no keyword");
    expect(!rulesForKeywords(11, true, "x", rules), "no such criterion");

#ifdef HTTRACK_VERSION_NUMBER
    // WinHTTrack's launch-check.cpp rows for the address box
    expectText(refusedLaunchWord("https://a.example/\r\nhttps://b.example/ -r6"), "", "addresses and a known option pass");
    expectText(refusedLaunchWord("https://a.example/x\"y"), "", "a quote inside is data");
    expectText(refusedLaunchWord(" \r\n\t "), "", "no word");
    expectText(refusedLaunchWord("https://a.example/\r\n\"https://b.example/\"\r\n\"c\""), "\"https://b.example/\"",
               "the first quoted address");
    expectText(refusedLaunchWord("https://a.example/ --no-such-option"), "--no-such-option", "an unknown option");
    expectText(refusedLaunchWord("+*.png\r\n-"), "-", "a bare sign");
    expectText(refusedLaunchWord("--" + QString(300, 'x')), "--" + QString(198, 'x') + "...", "a long word is cut");
#endif

    if (failures == 0) {
        std::printf("scanrules: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
