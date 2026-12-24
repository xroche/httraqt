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

static void expectWords(const QString &field, const QStringList &want, const char *what)
{
    const QStringList got = dangerousLaunchWords(field);

    if (got != want) {
        std::printf("FAIL: %s: got [%s], expected [%s]\n", what, qPrintable(got.join("][")), qPrintable(want.join("][")));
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

    // WinHTTrack's launch-check.cpp rows for the address box
    expectText(refusedLaunchWord("https://a.example/\r\nhttps://b.example/ -r6"), "", "addresses and a known option pass");
    expectText(refusedLaunchWord("https://a.example/x\"y"), "", "a quote inside is data");
    expectText(refusedLaunchWord(" \r\n\t "), "", "no word");
    expectText(refusedLaunchWord("https://a.example/\r\n\"https://b.example/\"\r\n\"c\""), "\"https://b.example/\"",
               "the first quoted address");
    expectText(refusedLaunchWord("https://a.example/ --no-such-option"), "--no-such-option", "an unknown option");
    expectText(refusedLaunchWord("+*.png\r\n-"), "-", "a bare sign");
    expectText(refusedLaunchWord("--" + QString(300, 'x')), "--" + QString(38, 'x') + "..." + QString(37, 'x'), "a long word is cut");

    // addresses, filters and harmless options pass
    expectWords("https://a.example/\r\n+*.png -*.gif\r\n+a.example/*", {}, "addresses and filters");
    expectWords("https://a.example/ -r3 -X0 -c8", {}, "harmless options");
    expectWords("", {}, "no word");
    expectWords("https://a.example/\n\n\n-V x", {"-V", "x"}, "-V below blank lines");
    expectWords("https://a.example/ -%W x", {"-%W", "x"}, "-%W");
    expectWords("-O x https://a.example/", {"-O", "x"}, "-O");
    expectWords("https://a.example/ --cookies-file x", {"--cookies-file", "x"}, "--cookies-file");
    expectWords("https://a.example/ -r3 +a +b +c +d -V x", {"-V", "x"}, "a late word after a safe option");
    expectWords("https://a.example/ -V" + QString(300, 'x'), {"-V" + QString(38, 'x') + "..." + QString(37, 'x')}, "a long word is cut");

    expectWords("-V a https://a.example/ -O b --cookies-file c", {"-V", "a", "-O", "b", "--cookies-file", "c"}, "every dangerous word");
    expectWords("https://a.example/ -V\x01 -%W " + QString(100, 'y'), {"-V<U+0001>", "-%W", QString(40, 'y') + "..." + QString(37, 'y')},
                "each word shown safely");
    expectText(launchWordList({"a", "b"}, "and %1 more"), "a\nb", "a short list");
    QStringList twelve;

    for (int i = 0; i < 12; i++) {
        twelve << QString::number(i);
    }

    expectText(launchWordList(twelve, "and %1 more"), "0\n1\n2\n3\n4\n5\n6\n7\n8\n9\nand 2 more", "a long list is cut");
    expectText(launchWordList(twelve.mid(0, 10), "and %1 more"), "0\n1\n2\n3\n4\n5\n6\n7\n8\n9", "ten words are all shown");
    expectText(launchWordList({QString(25, 'z')}, "and %1 more"), QString(20, 'z') + QChar(0x200B) + QString(5, 'z'), "each word wraps");

    expectText(maskedLogin("http://bob:s3cret@a.example/x?y#z"), "http://bob:***@a.example/x?y#z", "a password is masked");
    expectText(maskedLogin("HTTPs://AZaz09._~-:AZaz09._~-@h"), "HTTPs://AZaz09._~-:***@h", "every unreserved character");
    for (const char *whole : {"bob:pw@h", "//bob:pw@h", "://bob:pw@h", "1http://bob:pw@h", "svn+ssh://bob:pw@h",
                              "http://bob:pw@h@x", "http://bob:pw@h/x@y", "http://:pw@h", "http://bob:@h", "http://a:b:c@h",
                              "http://bob:a$b@h", "http://bob:a`b@h", "http://bob:a;b@h", "http://bob:a|b@h", "http://bob:a&b@h",
                              "http://bob:a<b@h", "http://bob:a>b@h", "http://bob:a(b@h", "http://bob:a)b@h", "http://bob:a\\b@h",
                              "http://bob:a b@h", "http://bob:a%41@h", "http://bob:a/b@h", "http://bob:a?b@h", "http://bob:a#b@h",
                              "http://bob:a+b@h", "http://b$b:pw@h", "http://b;b:pw@h", "http://b b:pw@h", "-Vhttp://bob:pw@h"}) {
        expectText(maskedLogin(whole), whole, "only a plain login is masked");
    }
    expectText(shownLaunchWord("http://bob:pw@h"), "http://bob:pw@h", "shownLaunchWord does not mask");
    const QString ctl = QString(QChar(1));
    expectWords("http://bob:pw@h/" + ctl, {"http://bob:***@h/<U+0001>"}, "a marked address is masked");
    expectWords("https://a.example/ http://bob:pw@h/" + ctl, {"http://bob:***@h/<U+0001>"}, "a marked address after an address");
    expectWords("https://a.example/ -V http://bob:pw@h", {"-V", "http://bob:pw@h"}, "an option value is shown whole");
    expectWords("https://a.example/ --cookies-file http://bob:pw@h", {"--cookies-file", "http://bob:pw@h"},
                "a long option value is shown whole");
    expectText(shownLaunchWord("a" + QString::fromUcs4(U"\U000E0041") + "b"), "a<U+E0041>b", "a format character past U+FFFF");
    expectText(wrappableWord(QString(45, 'W')), QString(20, 'W') + QChar(0x200B) + QString(20, 'W') + QChar(0x200B) + QString(5, 'W'),
               "a long word can wrap");
    expectText(wrappableWord(QString(19, 'a') + QString::fromUcs4(U"\U0001F600") + "b"),
               QString(19, 'a') + QString::fromUcs4(U"\U0001F600") + QChar(0x200B) + "b", "no break inside a surrogate pair");
    expectText(shownLaunchWord(QString("a") + QChar(0x202E) + "b" + QChar(0x2028) + "c" + QChar(1) + "d" + QChar(0xE9)),
               QString("a<U+202E>b<U+2028>c<U+0001>d") + QChar(0xE9), "control and bidi characters are shown as codes");
    expectText(shownLaunchWord(QString::fromUcs4(U"a\u00A0b\u3000c\u3164d\u115Fe\uFE0Ff\u2029g")),
               "a<U+00A0>b<U+3000>c<U+3164>d<U+115F>e<U+FE0F>f<U+2029>g", "spaces, fillers and selectors are shown as codes");
    for (char32_t u : {0xE000, 0x0378, 0x034F, 0x1160, 0x17B4, 0x17B5, 0xFFA0, 0x180B, 0x180F, 0xFE00, 0xE0100, 0xE01EF}) {
        expectText(shownLaunchWord(QString::fromUcs4(&u, 1)), QString("<U+%1>").arg(uint(u), 4, 16, QChar('0')).toUpper(),
                   "an invisible character is shown as a code");
    }
    expectText(shownLaunchWord(QString::fromUcs4(U"a b\u180A\u1810\uFE10")), QString::fromUcs4(U"a b\u180A\u1810\uFE10"),
               "a space and visible neighbors are shown as they are");
    expectText(shownLaunchWord(QString(80, 'a')), QString(80, 'a'), "80 characters are shown whole");

    // the check sees the words as the engine gets them
    const QString bom = QString(QChar(0xFEFF)) + "-V";
    expectWords("https://a.example/ " + bom + " x", {}, "U+FEFF stays in the word");
    expectWords("https://a.example/ " + bom + " x -O y", {"-O", "y"}, "U+FEFF beside a dangerous word");
    expectText(shownLaunchWord(bom), "<U+FEFF>-V", "U+FEFF is shown");

    const QString smile = QString::fromUcs4(U"\U0001F600");
    expectText(shownLaunchWord(QString(39, 'a') + smile + QString(60, 'b')), QString(39, 'a') + "..." + QString(37, 'b'),
               "no half surrogate pair on the left");
    expectText(shownLaunchWord(QString(60, 'a') + smile + QString(36, 'b')), QString(40, 'a') + "..." + QString(36, 'b'),
               "no half surrogate pair on the right");

    if (failures == 0) {
        std::printf("scanrules: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
