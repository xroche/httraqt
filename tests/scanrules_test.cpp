// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <vector>
#include "scanrules.h"
#include "check.h"

static void expectText(const QString &got, const QString &want, const char *what)
{
    if (got != want) {
        std::printf("FAIL: %s: got \"%s\", expected \"%s\"\n", what, qPrintable(got), qPrintable(want));
        failures++;
    }
}

static const QString notShown = "(%1 more characters not shown)";

static QString shown(const QString &word)
{
    return shownLaunchWord(word, notShown);
}

static void expectWords(const QString &field, const QStringList &want, const char *what)
{
    const QStringList got = dangerousLaunchWords(field, notShown);

    if (got != want) {
        std::printf("FAIL: %s: got [%s], expected [%s]\n", what, qPrintable(got.join("][")), qPrintable(want.join("][")));
        failures++;
    }
}

int main()
{
    // first, before any engine call
    expectWords("www.example.com#httrack-bundle=example.com", {}, "a login for the site's own domain, before any mirror");

    // The Web Addresses box refuses what the engine cannot copy, and names it.
    const struct {
        const char *box;
        const char *refused;
    } addresses[] = {
        {"www.example.com HTTPS://a/ ftp://b/ file:///tmp/x localhost:8080 [::1]:80/ bob:pw@host:1/ //c/", nullptr},
        {"a/ +mailto:x http://h?a=b:c http://h#x:y -mime:x b/", nullptr},
        {"a/\nmailto:x", "mailto:x"},
        {"a/ gopher://b/", "gopher://b/"},
        {"http:///x", "http:///x"},
        {"https://", "https://"},
        {"http://u@/", "http://u@/"},
        {"host:port/", "host:port/"},
        {"[::1", "[::1"},
        {"a/ http:// b/", "http://"},
        {"http://u:p?w@h/ http://u:a?b#c\\d@h/ //u:p#w@h u:p?w@h:80/x http://h\\x http://u:p@ss@h/ a/?x=y@z", nullptr},
        {"a/ -%X X-Key:abc -%b ::1 -@H a:1,b:2 -%C a:8080=b -%F <!--x:y-->", nullptr},
        {"a/ -* mailto:x", "mailto:x"},
        {"svn+ssh://h/", "svn+ssh://h/"},
        {"h:65535/ h:65536/", "h:65536/"},
        {"http:127.0.0.1:80/x HTTP:h/ Ftp:h file:x h:018777/", nullptr},
        {"h:1/ h:0/", "h:0/"},
        {"h:99999999999/", "h:99999999999/"},
        {"http://u:a/b@h/", "http://u:a/b@h/"},
    };

    for (const auto &a : addresses) {
        int at = -1;
        const QString got = refusedAddress(a.box, &at);
        expect(a.refused == nullptr ? got.isNull() : got == a.refused && QString(a.box).mid(at, got.size()) == got, a.box);
    }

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
    expectText(addRules("+*.gif +*.gifx\n-*.zip", {"-*.gif", "-*.png"}), "+*.gifx\n-*.zip\n-*.gif\n-*.png",
               "new rules go last, replacing the same rule with the other sign");
    expectText(addRules("+*", {"-*.gif"}), "+*\n-*.gif", "a new rule follows a broad one, so it wins");
    expectText(addRules("+*.png\n-*.gif\n-*.zip", {"-*.gif", "-*.png"}), "-*.zip\n-*.gif\n-*.png", "an old copy under either sign moves to the end");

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
    expectText(refusedLaunchWord("https://a.example/\r\nhttps://b.example/ -r6", notShown), "", "addresses and a known option pass");
    expectText(refusedLaunchWord("https://a.example/x\"y", notShown), "", "a quote inside is data");
    expectText(refusedLaunchWord(" \r\n\t ", notShown), "", "no word");
    expectText(refusedLaunchWord("https://a.example/\r\n\"https://b.example/\"\r\n\"c\"", notShown), "\"https://b.example/\"",
               "the first quoted address");
    expectText(refusedLaunchWord("https://a.example/ --no-such-option", notShown), "--no-such-option", "an unknown option");
    expectText(refusedLaunchWord("+*.png\r\n-", notShown), "-", "a bare sign");
    expectText(refusedLaunchWord("--" + QString(1100, 'x'), notShown), "--" + QString(998, 'x') + " (102 more characters not shown)",
               "a long word is cut");

    // addresses, filters and harmless options pass
    expectWords("https://a.example/\r\n+*.png -*.gif\r\n+a.example/*", {}, "addresses and filters");
    expectWords("https://a.example/ -r3 -X0 -c8", {}, "harmless options");
    expectWords("+*.png +*.gif\r\n-ad.doubleclick.net/* -mime:application/foobar\r\n+*.html*[<10] -*[path]/x", {},
                "the default and size, mime and path scan rules");
    expectWords("+*.png\r\n-c8 --near", {}, "harmless option words in a scan rules box");
    expectWords("+*.png\r\n-V x", {"-V", "x"}, "-V in a scan rules box");
    expectWords("", {}, "no word");
    expectWords("https://a.example/\n\n\n-V x", {"-V", "x"}, "-V below blank lines");
    expectWords("https://a.example/ -%W x", {"-%W", "x"}, "-%W");
    expectWords("-O x https://a.example/", {"-O", "x"}, "-O");
    expectWords("https://a.example/ --cookies-file x", {"--cookies-file", "x"}, "--cookies-file");
    expectWords("https://a.example/ -r3 +a +b +c +d -V x", {"-V", "x"}, "a late word after a safe option");
    expectWords("https://a.example/ -V" + QString(300, 'x'), {"-V" + QString(300, 'x')}, "a long word is shown whole");

    expectWords("-V a https://a.example/ -O b --cookies-file c", {"-V", "a", "-O", "b", "--cookies-file", "c"}, "every dangerous word");
    expectWords("https://a.example/ -V\x01 -%W " + QString(100, 'y'), {"-V<U+0001>", "-%W", QString(100, 'y')},
                "each word shown safely");
    const QString lro(QChar(0x202D)), pdf(QChar(0x202C));
    expectText(launchWordList({"a", "b"}, "and %1 more"), lro + "a" + pdf + "\n\n" + lro + "b" + pdf, "a short list");
    QStringList twelve, ten;

    for (int i = 0; i < 12; i++) {
        twelve << QString::number(i);

        if (i < 10) {
            ten << lro + QString::number(i) + pdf;
        }
    }

    expectText(launchWordList(twelve, "and %1 more"), ten.join("\n\n") + "\n\nand 2 more", "a long list is cut");
    expectText(launchWordList(twelve.mid(0, 10), "and %1 more"), ten.join("\n\n"), "ten words are all shown");
    expectText(launchWordList(twelve, "and %1 more", 12), ten.join("\n\n") + "\n\n" + lro + "10" + pdf + "\n\n" + lro + "11" + pdf,
               "a raised cap shows every word");
    expectText(launchWordList({QString(25, 'z')}, "and %1 more"), lro + QString(25, 'z') + pdf, "a word is listed as it is");

    expectWords("https://a.example/ -V " + QString(1010, 'x'), {"-V", QString(1000, 'x') + " (10 more characters not shown)"}, "a long dangerous word is cut");
    expectWords("https://a.example/ -OV x http://bob:pw@h", {"-OV", "x", "http://bob:pw@h"}, "a value is shown whole");
    expectText(shown("a" + QString::fromUcs4(U"\U000E0041") + "b"), "a<U+E0041>b", "a format character past U+FFFF");
    expectText(shown(QString("a") + QChar(0x202E) + "b" + QChar(0x2028) + "c" + QChar(1) + "d" + QChar(0xE9)),
               QString("a<U+202E>b<U+2028>c<U+0001>d") + QChar(0xE9), "control and bidi characters are shown as codes");
    expectText(shown(QString::fromUcs4(U"a\u00A0b\u3000c\u3164d\u115Fe\uFE0Ff\u2029g")),
               "a<U+00A0>b<U+3000>c<U+3164>d<U+115F>e<U+FE0F>f<U+2029>g", "spaces, fillers and selectors are shown as codes");
    for (char32_t u : {0xE000, 0x0378, 0x034F, 0x1160, 0x17B4, 0x17B5, 0xFFA0, 0x180B, 0x180F, 0xFE00, 0xE0100, 0xE01EF, 0x2800, 0xFFFC,
                       0x0301, 0x16FE4, 0x1D159, 0x1F600, 0x7F, 0x09}) {
        expectText(shown(QString::fromUcs4(&u, 1)), QString("<U+%1>").arg(uint(u), 4, 16, QChar('0')).toUpper(),
                   "an invisible character is shown as a code");
    }
    expectText(shown(QString(QChar(0xD800)) + "a"), "<U+D800>a", "a lone surrogate is shown as a code");
    const QString letters = QString::fromUcs4(U"a b~\u00C9\u043F\u0440\u0438\u4E2D\u6587\u0645\u0631\u1810\u00BD\U00020000");
    expectText(shown(letters), letters, "ASCII, a space, letters and numbers of any script are shown as typed");
    expectText(shown(QString(65, 'a') + QChar(1) + QString(64, 'b')), QString(65, 'a') + "<U+0001>" + QString(64, 'b'),
               "a long word is not cut");
    expectText(shown(QString(1000, 'a')), QString(1000, 'a'), "1000 characters are shown whole");
    expectText(shown(QString(1500, 'a')), QString(1000, 'a') + " (500 more characters not shown)", "a cut word says so");

    // the check sees the words as the engine gets them
    const QString bom = QString(QChar(0xFEFF)) + "-V";
    expectWords("https://a.example/ " + bom + " x", {}, "U+FEFF stays in the word");
    expectWords("https://a.example/ " + bom + " x -O y", {"-O", "y"}, "U+FEFF beside a dangerous word");
    expectText(shown(bom), "<U+FEFF>-V", "U+FEFF is shown");

    const QString pair = QString::fromUcs4(U"\U00020000"); // a letter past U+FFFF
    expectText(shown(QString(999, 'a') + pair + pair), QString(999, 'a') + pair + " (1 more characters not shown)",
               "the cut counts characters, not halves of a pair");
    expectText(shown(pair.repeated(10) + QString(995, 'a')), pair.repeated(10) + QString(990, 'a') + " (5 more characters not shown)",
               "a pair counts as one character");

    if (failures == 0) {
        std::printf("scanrules: all checks passed\n");
    }

    return exitCode();
}
