// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cmath>
#include <climits>
#include <cstdio>
#include <cstring>
#include <QBuffer>
#include <QRegularExpression>
#include <QFile>
#include <QSet>
#include <QTemporaryDir>
#include "options.h"
#include "wini.h"

static int failures = 0;
static QSettings::Format iniFormat;
static QTemporaryDir *tmpDir;
static const char *clamp = "9007199254740992"; // 2^53

static void expect(bool ok, const QString &what, const QString &detail)
{
    if (!ok) {
        std::printf("FAIL: %s: %s\n", qPrintable(what.trimmed()), qPrintable(detail));
        failures++;
    }
}

static void expectInt(cOptions &o, const char *name, int expected)
{
    int n = 12345;
    o.GetProfile(name, n);
    expect(n == expected, name, QString("int %1, expected %2").arg(n).arg(expected));
}

static void expectMB(cOptions &o, const char *name, double expected)
{
    double f = 12345;
    o.GetProfile(name, f);
    expect(f == expected, name, QString("%1, expected %2").arg(f, 0, 'g', 17).arg(expected, 0, 'g', 17));
}

// A new file each time, because QSettings serves a path it has seen from its in-process cache.
static QString newPath()
{
    static int count = 0;
    return tmpDir->filePath(QString("winprofile%1.ini").arg(count++));
}

static void load(cOptions &o, const QByteArray &ini)
{
    const QString path = newPath();
    QFile f(path);
    expect(f.open(QIODevice::WriteOnly), "open the profile", path);
    f.write(ini);
    f.close();
    cOptions::prOptions.clear();
    QSettings s(path, iniFormat);
    o.loadOptions(&s);
}

static QByteArray save(cOptions &o)
{
    const QString path = newPath();
    {
        QSettings s(path, iniFormat);
        o.saveOptions(&s, false);
    }
    QFile f(path);
    expect(f.open(QIODevice::ReadOnly), "read the profile", path);
    return f.readAll();
}

static QString cmdLine(cOptions &o)
{
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    return o.cmdArgumentsOptions(0) + " "; // The space lets "-cN " match the last word.
}

static void expectArg(cOptions &o, const char *what, const QString &arg)
{
    const QString argv = cmdLine(o);
    expect(argv.contains(arg), what, QString("%1 missing in %2").arg(arg, argv));
}

static void expectNoArg(cOptions &o, const char *what, const QString &arg)
{
    const QString argv = cmdLine(o);
    expect(!argv.contains(arg), what, QString("%1 found in %2").arg(arg, argv));
}

// Applies the profile to opt as during a mirror, which the live setter requires.
static void applyLive(cOptions &o, httrackp *opt)
{
    opt->state._hts_in_mirror = 1;
    o.liveApplied.clear(); // a fresh opt has none of the profile's options yet
    o.applyLiveOptions(opt);
    opt->state._hts_in_mirror = 0;
}

// Applies the profile to a fresh opt.
static httrackp *liveOpt(cOptions &o)
{
    httrackp *opt = hts_create_opt();
    applyLive(o, opt);
    return opt;
}

static void expectMaxsite(cOptions &o, const char *what, qint64 expected)
{
    httrackp *opt = hts_create_opt();
    opt->maxsite = 123; // so that a no-op fails
    applyLive(o, opt);
    // The live setter clears a limit to 0, but copy_htsopt() clears it to -1.
    expect(expected == -1 ? opt->maxsite <= 0 : opt->maxsite == expected, what, QString("maxsite %1, expected %2").arg(opt->maxsite).arg(expected));
    hts_free_opt(opt);
}

// Byte limits must come back exact after load, save and on the command line.
static void testRoundTrip(cOptions &o)
{
    load(o, "WildCardFilters=+*.png%0d%0a-*.zip\n");
    expect(cOptions::prOptions["WildCardFilters"] == "+*.png\n-*.zip", "CRLF rules load as LF lines", cOptions::prOptions["WildCardFilters"].toString());
    expect(save(o).contains("\nWildCardFilters=+*.png%0d%0a-*.zip\n"), "the lines save back with CRLF, as WinHTTrack reads them", save(o));
    load(o, "OtherHeaders=X-A: 1%0aX-B: 2\n");
    expect(cOptions::prOptions.value("OtherHeaders").toString() == "X-A: 1\nX-B: 2", "headers decoded",
           cOptions::prOptions.value("OtherHeaders").toString());
    expect(save(o).contains("OtherHeaders=X-A: 1%0d%0aX-B: 2\n"), "headers saved back with CRLF", save(o));
    load(o, "CookiesFile=/home/me/c j.txt\n");
    expect(save(o).contains("CookiesFile=/home/me/c j.txt\n"), "the cookies file is saved back", "");
    // WinHTTrack writes '"' raw and '=' as %3d.
    load(o, "OtherHeaders=If-None-Match: \"a%3db\"\n");
    expect(cOptions::prOptions.value("OtherHeaders").toString() == "If-None-Match: \"a=b\"", "quotes and %3d read",
           cOptions::prOptions.value("OtherHeaders").toString());
    expect(save(o).contains("OtherHeaders=If-None-Match: \"a=b\"\n"), "quotes saved back", "");

    // As in WinHTTrack, an absent Accept-Language takes the default, but a saved empty one sends none.
    o.selectedLang = "fr";
    load(o, "Depth=1\n");
    expect(save(o).contains("AcceptLanguage=fr, en, *\n"), "an absent language saves the default", "");
    expectArg(o, "an absent language", "-%l \"fr, en, *\" ");
    load(o, "AcceptLanguage=\n");
    expect(save(o).contains("AcceptLanguage=\n"), "an empty language is saved back empty", "");
    expectNoArg(o, "an empty language", "-%l");
    load(o, save(o));
    expectNoArg(o, "an empty language after a round trip", "-%l");
    o.selectedLang.clear();

    const struct {
        const char *line;
        const char *arg;
    } cases[] = {
        {"MaxRate=25000\n", "-A25000 "},
        {"MaxRate=50\n", "-A50 "},
        {"MaxHtml=1000000\n", "-m0,1000000 "},
        {"MaxOther=1000000\n", "-m1000000,0 "},
        {"MaxAll=123456789\n", "-M123456789 "},
        {"MaxAll=4294967296\n", "-M4294967296 "},
    };

    for (const auto &c : cases) {
        load(o, c.line);
        expect(save(o).contains(c.line), c.line, "not saved back exactly");
        expectArg(o, c.line, c.arg);
    }
}

// Saved bytes are MB * 1048576, and 4096 MB is past the int range.
static void testSave(cOptions &o)
{
    o.initOptions();
    cOptions::prOptions["MaxHtml"] = 2.5;
    cOptions::prOptions["MaxOther"] = 0.25;
    cOptions::prOptions["MaxAll"] = 4096.0;
    const QByteArray ini = save(o);

    for (const char *line : {"MaxHtml=2621440\n", "MaxOther=262144\n", "MaxAll=4294967296\n", "MaxRate=\n"}) {
        expect(ini.contains(line), line, "missing from winprofile.ini");
    }
}

// Non-finite, negative, huge and non-numeric limits are unset or clamped.
static void testHostile(cOptions &o)
{
    for (const char *line : {"MaxAll=inf\n", "MaxAll=nan\n", "MaxAll=-inf\n", "MaxAll=-5\n"}) {
        load(o, line);
        expectMB(o, "MaxAll", -1);
        expectNoArg(o, line, "-M");
    }

    // The dialog reads "inf" and "nan" as doubles, so they can reach prOptions unfiltered.
    for (double mb : {INFINITY, NAN}) {
        o.initOptions();
        cOptions::prOptions["MaxAll"] = mb;
        expectNoArg(o, "non-finite MaxAll", "-M");
        expectMaxsite(o, "non-finite MaxAll", -1);
    }

    load(o, "MaxRate=4294967296\n");
    expectArg(o, "MaxRate=4294967296", "-A2147483647 ");
    httrackp *opt = hts_create_opt();
    opt->bypass_limits = HTS_TRUE; // or the engine caps maxrate itself
    applyLive(o, opt);
    expect(opt->maxrate == INT_MAX, "MaxRate=4294967296", QString("maxrate %1").arg(opt->maxrate));
    hts_free_opt(opt);

    load(o, "MaxAll=99999999999999999999\n");
    expectArg(o, "MaxAll=99999999999999999999", QString("-M%1 ").arg(clamp));
    load(o, "MaxHtml=99999999999999999999\nMaxOther=99999999999999999999\n");
    expectArg(o, "huge MaxHtml and MaxOther", QString("-m%1,%1 ").arg(clamp));

    load(o, "MaxRate=abc\n");
    expectMB(o, "MaxRate", -1);
    load(o, "MaxAll=0\n");
    expectMB(o, "MaxAll", 0);
    expect(save(o).contains("MaxAll=0\n"), "MaxAll=0", "not saved as 0");
    expectMaxsite(o, "MaxAll=0", -1);
}

// Sets -1, as the options dialog stores for an empty field.
static void testClear(cOptions &o)
{
    load(o, "MaxAll=123456789\n");
    cOptions::prOptions["MaxAll"] = -1.0;
    const QByteArray ini = save(o);
    expect(ini.contains("MaxAll=\n"), "cleared MaxAll", "not saved as empty");
    load(o, ini);
    expectNoArg(o, "cleared MaxAll", "-M");

    // WinHTTrack loads a key saved empty as empty, not as the default.
    cOptions::prOptions["WildCardFilters"] = QString();
    cOptions::prOptions["BuildString"] = QString();
    load(o, save(o));
    expect(cOptions::prOptions["WildCardFilters"].toString().isEmpty(), "cleared WildCardFilters",
           cOptions::prOptions["WildCardFilters"].toString());
    expect(cOptions::prOptions["BuildString"].toString().isEmpty(), "cleared BuildString",
           cOptions::prOptions["BuildString"].toString());
}

// 0.1 MB is 104857.6 bytes, which must round up rather than truncate.
static void testRounding(cOptions &o)
{
    o.initOptions();
    cOptions::prOptions["MaxAll"] = 0.1;
    expectArg(o, "MaxAll=0.1 MB", "-M104858 ");
    expect(save(o).contains("MaxAll=104858\n"), "MaxAll=0.1 MB", "not saved as 104858");
}

// Every value loads as text, so leading zeros survive and only the option's type makes it a number.
static void testWiniText(cOptions &o)
{
    QByteArray ini("A=-5\nB=+5\nC=5\nD=0123\n");
    QBuffer buf(&ini);
    buf.open(QIODevice::ReadOnly);
    QSettings::SettingsMap map;
    readWIniFile(buf, map);

    for (const char *key : {"A", "B", "C", "D"}) {
        expect(map[key].typeId() == QMetaType::QString, key, "did not load as text");
    }

    expect(map["D"].toString() == "0123", "D", map["D"].toString());

    const QByteArray big = "99999999999999999999999";
    load(o, QByteArray("Category=0123\nWarcFile=" + big + "\nDepth=0123\nSockets=4294967297\nExtDepth=" + big + "\nMaxAll=" + big + "\nProxyPort=4294967297\n"));
    expect(cOptions::prOptions.value("Category").toString() == "0123", "Category=0123", cOptions::prOptions.value("Category").toString());
    expect(cOptions::prOptions.value("WarcFile").toString() == big, "WarcFile over 64 bits", cOptions::prOptions.value("WarcFile").toString());
    expectInt(o, "Depth", 123);
    expectInt(o, "Sockets", -1); // over 32 bits keeps the default rather than wrapping
    expectInt(o, "Port", -1); // the old ProxyPort key too
    expectInt(o, "ExtDepth", -1);
    expect(cOptions::prOptions.value("MaxAll").toDouble() > 0, "MaxAll over 64 bits", cOptions::prOptions.value("MaxAll").toString());

    const QByteArray saved = save(o);
    expect(saved.contains("Category=0123\n") && saved.contains(QByteArray("WarcFile=" + big + "\n")) && saved.contains("Depth=123\n"),
           "leading zeros saved back", QString::fromUtf8(saved));
}

static void testArgs(cOptions &o)
{
    o.initOptions();
    cOptions::prOptions["RewriteLinks"] = 0;
    cOptions::prOptions["MaxAll"] = 1.0;
    cOptions::prOptions["MaxHtml"] = 2.5;
    cOptions::prOptions["MaxOther"] = 0.25;
    cOptions::prOptions["MaxRate"] = 0.5;
    expectArg(o, "MaxAll with RewriteLinks=0", "-M1048576 ");
    expectArg(o, "MaxHtml and MaxOther", "-m262144,2621440 ");
    expectArg(o, "MaxRate", "-A524288 ");

    httrackp *opt = liveOpt(o);
    expect(opt->maxsite == 1048576, "maxsite", QString::number(opt->maxsite));
    expect(opt->maxfile_html == 2621440, "maxfile_html", QString::number(opt->maxfile_html));
    expect(opt->maxfile_nonhtml == 262144, "maxfile_nonhtml", QString::number(opt->maxfile_nonhtml));
    expect(opt->maxrate == 524288, "maxrate", QString::number(opt->maxrate));
    hts_free_opt(opt);
}

// Lists the live fields, so that a failure names the field that broke.
static QString liveFields(const httrackp *opt)
{
    return QString("test-all %1 parseall %2 near %3 errpage %4 external %5 delete_old %6 hostcontrol %7 maxsoc %8 "
                   "nonhtml %9 html %10 maxsite %11 fragment %12 maxtime %13 timeout %14 rateout %15 retry %16 "
                   "maxrate %17 maxconn %18")
           .arg((opt->travel & HTS_TRAVEL_TEST_ALL) != 0).arg(opt->parseall).arg(opt->nearlink).arg(opt->errpage)
           .arg(opt->external).arg(opt->delete_old).arg(opt->hostcontrol).arg(opt->maxsoc).arg(opt->maxfile_nonhtml)
           .arg(opt->maxfile_html).arg(opt->maxsite).arg(opt->fragment).arg(opt->maxtime).arg(opt->timeout)
           .arg(opt->rateout).arg(opt->retry).arg(opt->maxrate).arg(opt->maxconn);
}

static void testLive(cOptions &o)
{
    o.initOptions();
    httrackp *opt = hts_create_opt();
    opt->state._hts_in_mirror = 1;

    // The defaults are under every cap, so a clamp means a wrong fallback.
    for (const QString &arg : o.liveOptionArgs()) {
        const hts_live_result r = hts_set_live_option(opt, arg.toUtf8().constData());
        expect(r == HTS_LIVE_OK, arg, QString("result %1").arg(r));
    }

    opt->state._hts_in_mirror = 0;
    hts_free_opt(opt);

    // Set every live field away from its default.
    const QMap<QString, QVariant> changed = {
        {"Test", 1}, {"ParseAll", 0}, {"Near", 0}, {"NoErrorPages", 1}, {"NoExternalPages", 0},
        {"NoPurgeOldFiles", 1}, {"RemoveTimeout", 1}, {"RemoveRateout", 1}, {"Sockets", 3},
        {"MaxOther", 1.0}, {"MaxHtml", 2.0}, {"MaxAll", 3.0}, {"MaxWait", 1000}, {"MaxTime", 60},
        {"TimeOut", 30}, {"RateOut", 7}, {"Retry", 5}, {"MaxRate", 0.5}, {"MaxConn", 2},
        {"BrowserID", QString("Agent (%s)\r\nX-Evil: 1")}, {"osID", QString("Linux")},
    };

    for (auto it = changed.constBegin(); it != changed.constEnd(); ++it) {
        cOptions::prOptions[it.key()] = it.value();
    }

    expectArg(o, "Sockets=3", "-c3 ");
    opt = liveOpt(o);
    expect((opt->travel & HTS_TRAVEL_TEST_ALL) != 0 && !opt->parseall && !opt->nearlink && !opt->errpage
           && !opt->external && !opt->delete_old, "changed switches", liveFields(opt));
    expect(opt->hostcontrol == 3, "RemoveTimeout and RemoveRateout", QString::number(opt->hostcontrol));
    expect(opt->maxsoc == 3, "Sockets=3", QString::number(opt->maxsoc));
    expect(opt->maxfile_nonhtml == 1048576 && opt->maxfile_html == 2097152 && opt->maxsite == 3145728,
           "MaxOther, MaxHtml and MaxAll", liveFields(opt));
    expect(opt->fragment == 1000 && opt->maxtime == 60, "MaxWait and MaxTime", liveFields(opt));
    expect(opt->timeout == 30 && opt->rateout == 7 && opt->retry == 5, "TimeOut, RateOut and Retry",
           liveFields(opt));
    expect(opt->maxrate == 524288 && opt->maxconn == 2, "MaxRate and MaxConn", liveFields(opt));
    expect(strcmp(StringBuff(opt->user_agent), "Agent (Linux)  X-Evil: 1") == 0, "BrowserID on one line",
           StringBuff(opt->user_agent));

    // Emptied fields take the engine's defaults on the same running mirror.
    o.initOptions();
    cOptions::prOptions["BrowserID"] = QString();
    cOptions::prOptions["Sockets"] = -1;
    httrackp *def = hts_create_opt();
    expectNoArg(o, "Sockets=-1", " -c");
    applyLive(o, opt);
    expect((opt->travel & HTS_TRAVEL_TEST_ALL) == 0 && opt->parseall && !opt->nearlink && opt->errpage
           && !opt->external && opt->delete_old, "default switches", liveFields(opt));
    expect(opt->hostcontrol == 0 && opt->maxsoc == def->maxsoc, "hostcontrol and Sockets", liveFields(opt));
    cOptions::prOptions["Sockets"] = 0;
    expectArg(o, "Sockets=0", " -c0 ");
    expect(o.liveOptionArgs().contains("-c0"), "Sockets=0 live", o.liveOptionArgs().join(' '));
    cOptions::prOptions["Sockets"] = -1;
    expect(opt->maxfile_nonhtml <= 0 && opt->maxfile_html <= 0 && opt->maxsite <= 0 && opt->fragment <= 0
           && opt->maxtime <= 0, "cleared limits", liveFields(opt));
    expect(opt->timeout == def->timeout && opt->rateout == def->rateout && opt->retry == def->retry
           && opt->maxrate == def->maxrate && opt->maxconn == def->maxconn, "engine defaults", liveFields(opt));
    expect(strcmp(StringBuff(opt->user_agent), StringBuff(def->user_agent)) == 0, "empty BrowserID",
           StringBuff(opt->user_agent));
    cOptions::prOptions["BrowserID"] = QString(HTS_NOPARAM);
    applyLive(o, opt);
    expect(!opt->user_agent_send, "BrowserID (none) live", StringBuff(opt->user_agent));
    hts_free_opt(def);
    hts_free_opt(opt);
}

// The vectors all three front ends agree on (httrack's data/winprofile-escapes.tsv).
static void testCodec()
{
    const struct {
        const char *raw;
        const char *encoded;
    } cases[] = {
        {"", ""}, {"abc", "abc"}, {"a b", "a b"}, {"100%", "100%%"}, {"%%", "%%%%"}, {"a\rb", "a%0db"},
        {"a\nb", "a%0ab"}, {"a\tb", "a%09b"}, {"\r\n", "%0d%0a"}, {"a\r\nb", "a%0d%0ab"}, {"-", "-"},
    };

    for (const auto &c : cases) {
        QString v = c.raw;
        cOptions::profile_code(v);
        expect(v == c.encoded, "encode", QString("%1, expected %2").arg(v, c.encoded));
        v = c.encoded;
        cOptions::profile_decode(v);
        expect(v == c.raw, "decode", QString("%1 gave %2").arg(c.encoded, v));
    }

    QString v = "%41 %0D %zz %";
    cOptions::profile_decode(v);
    expect(v == "%41 \r %zz %", "other escapes pass", v);
}

static QString writeProfile(const QByteArray &ini)
{
    const QString path = newPath();
    QFile f(path);
    expect(f.open(QIODevice::WriteOnly), "open the profile", path);
    f.write(ini);
    return path;
}

static QByteArray readFile(const QString &path)
{
    QFile f(path);
    expect(f.open(QIODevice::ReadOnly), "read the profile", path);
    return f.readAll();
}

// QSettings caches by path, so only a copy makes the reader run again on the saved file.
static void reread(const QString &path, const char *key, const QString &want, const char *what)
{
    const QString copy = newPath();
    expect(QFile::copy(path, copy), what, "copy " + path);
    QSettings s(copy, iniFormat);
    expect(s.value(key).toString() == want, what, "reread " + s.value(key).toString());
}

// Windows-1252 code chart: E9 is é, 80 is €, 9C is œ, and 81 is undefined, so it stays U+0081.
static void testWiniCharset()
{
    const QString cafe = "caf" + QString(QChar(0xE9));
    const QString cp1252 = cafe + QChar(0x20AC) + QChar(0x0153) + QChar(0x0081);
    const QByteArray utf8Cp1252 = "caf\xc3\xa9\xe2\x82\xac\xc5\x93\xc2\x81";
    const QByteArray mixed = "Charset=UTF-8\nDepth=5\nName=caf\xc3\xa9\nPath=caf\xe9\n";
    QByteArray all32 = "Depth=5\nPath=";

    for (int b = 0x80; b < 0xA0; b++) {
        all32 += char(b);
    }

    all32 += "\n";
    // Each 0x80-0x9F byte as the Windows-1252 chart names it, then in UTF-8.
    const QString chart = QString::fromUtf8("€\xc2\x81‚ƒ„…†‡ˆ‰Š‹Œ\xc2\x8dŽ\xc2\x8f\xc2\x90‘’“”•–—˜™š›œ\xc2\x9džŸ");
    const QByteArray mixedSaved = "Charset=UTF-8\nDepth=5\nName=caf\xc3\xa9\nPath=caf\xc3\xa9\n";
    // UTF-8 bytes of é read as Windows-1252.
    const QString cafeAsCp1252 = "caf" + QString(QChar(0xC3)) + QChar(0xA9);
    const QByteArray cp1252Saved = "Charset=UTF-8\nDepth=5\nName=caf\xc3\xa9\nPath=caf\xc3\x83\xc2\xa9\n";
    const struct {
        const char *what;
        QByteArray ini;
        const char *key;
        QString want;
        QByteArray saved;
    } rows[] = {
        {"cp1252 profile", "Depth=5\nPath=caf\xe9\x80\x9c\x81\n", "Path", cp1252, "Charset=UTF-8\nDepth=5\nPath=" + utf8Cp1252 + "\n"},
        {"declared UTF-8, stray cp1252 line", mixed, "Path", cafe, mixedSaved},
        {"declared charset=utf-8", "charset=utf-8\nDepth=5\nName=caf\xc3\xa9\nPath=caf\xe9\n", "Name", cafe, mixedSaved},
        {"declared Charset=utf8", "Charset=utf8\nDepth=5\nName=caf\xc3\xa9\nPath=caf\xe9\n", "Name", cafe, mixedSaved},
        {"all of 0x80-0x9F", all32, "Path", chart, "Charset=UTF-8\nDepth=5\nPath=" + chart.toUtf8() + "\n"},
        {"cp1252 line before a UTF-8 line", "Depth=5\nName=caf\xe9\nPath=caf\xc3\xa9\n", "Path", cafeAsCp1252, cp1252Saved},
        {"a section line between them", "Depth=5\nName=caf\xe9\n[x]\nPath=caf\xc3\xa9\n", "Path", cafeAsCp1252, cp1252Saved},
        {"Charset=windows-1252", "Charset=windows-1252\nDepth=5\nName=caf\xc3\xa9\nPath=caf\xe9\n", "Name", cafeAsCp1252,
         "Charset=UTF-8\nDepth=5\nName=" + cafeAsCp1252.toUtf8() + "\nPath=caf\xc3\xa9\n"},
        {"HTTraQt 1.4.11 UTF-8 profile", "Depth=5\nPath=caf\xc3\xa9\n", "Path", cafe, "Charset=UTF-8\nDepth=5\nPath=caf\xc3\xa9\n"},
        {"spaced utf8 and a second Charset", "Charset = utf8 \ncharset=Windows-1252\nDepth=5\nName=caf\xc3\xa9\nPath=caf\xe9\n", "Name",
         cafe, mixedSaved},
        {"Charset after a UTF-8 line", "Name=caf\xc3\xa9\nCharset=UTF-8\nDepth=5\nPath=caf\xe9\n", "Name", cafe, mixedSaved},
        {"UTF-8 BOM", "\xef\xbb\xbf" + mixed, "Name", cafe, mixedSaved},
    };

    for (const auto &row : rows) {
        const QString path = writeProfile(row.ini);
        QByteArray changed = row.saved;
        changed.replace("Depth=5", "Depth=7");
        {
            QSettings s(path, iniFormat);
            expect(s.value(row.key).toString() == row.want, row.what, "read " + s.value(row.key).toString());
            s.setValue("Depth", "5");
            s.sync();
            expect(readFile(path) == row.saved, row.what, QString("unchanged save gave ") + readFile(path).toHex(' '));
            s.setValue("Depth", "7");
        }
        expect(readFile(path) == changed, row.what, QString("save gave ") + readFile(path).toHex(' '));
        reread(path, row.key, row.want, row.what);

        // A second save in this process reads through QSettings' cache, and must stay UTF-8 too.
        {
            QSettings s(path, iniFormat);
            s.setValue("Depth", "9");
        }
        changed.replace("Depth=7", "Depth=9");
        expect(readFile(path) == changed, row.what, QString("second save gave ") + readFile(path).toHex(' '));
        reread(path, row.key, row.want, row.what);
    }
}

// Old HTTraQt keys load, and a save writes the WinHTTrack keys.
static void testKeys(cOptions &o)
{
    load(o, "ProxyPort=8080\nDebug=1\nDos=0\nISO9660=1\n");
    expectInt(o, "Port", 8080);
    expectInt(o, "DebugMode", 1);
    expectInt(o, "ISO9660", 1);
    const QByteArray ini = save(o);
    expect(ini.contains("\nDos=2\n") && !ini.contains("ISO9660") && ini.contains("\nPort=8080\n")
           && ini.contains("\nDebugMode=1\n") && ini.contains("ProfileFormat=1\n"), "WinHTTrack keys", ini);

    // A save drops the old keys from the file it rewrites.
    const QString path = newPath();
    QFile f(path);
    expect(f.open(QIODevice::WriteOnly), "open the profile", path);
    f.write("BuildTopIndex=1\nDos=0\nISO9660=1\nProxyPort=8080\nDebug=1\nProxyLogin=u\nProxyPass=p\n");
    f.close();
    {
        QSettings s(path, iniFormat);
        o.loadOptions(&s);
        cOptions::prOptions["ISO9660"] = 0;
        o.saveOptions(&s, false);
    }
    expect(f.open(QIODevice::ReadOnly), "read the resaved profile", path);
    const QByteArray resaved = f.readAll();
    f.close();
    expect(resaved.contains("\nDos=0\n") && !resaved.contains("ISO9660") && !resaved.contains("ProxyPort")
           && !resaved.contains("Debug=") && !resaved.contains("ProxyLogin")
           && !resaved.contains("ProxyPass"), "old keys removed", resaved);

    // Other front ends must read an empty field as unset.
    o.initOptions();
    cOptions::prOptions["TimeOut"] = -1;
    cOptions::prOptions["MaxRate"] = -1.0;
    cOptions::prOptions["Sockets"] = -1;
    const QByteArray unset = save(o);
    expect(unset.contains("\nTimeOut=\n") && unset.contains("\nMaxRate=\n") && unset.contains("\nSockets=\n"),
           "unset values", unset);

    // Values survive the file, not only the codec.
    o.initOptions();
    cOptions::prOptions["Footer"] = QString("a%0d\nb 100%%");
    load(o, save(o));
    QString footer;
    o.GetProfile("Footer", footer);
    expect(footer == "a%0d b 100%%", "Footer round trip, on one line", footer);
    o.initOptions();
    cOptions::prOptions["AcceptDefault"] = QString("text/html;q=0.9, */*");
    cOptions::prOptions["AcceptEmbed"] = QString("a=b");
    load(o, save(o));
    expect(o.GetProfile("AcceptDefault").toString() == "text/html;q=0.9, */*" && o.GetProfile("AcceptEmbed").toString() == "a=b",
           "Accept round trip", o.GetProfile("AcceptDefault").toString());

    // The proxy login of older versions moves into Proxy, and its keys leave the file.
    load(o, "Proxy=h\nProxyLogin=u%%1\nProxyPass=p w%%\n");
    QString proxy;
    o.GetProfile("Proxy", proxy);
    expect(proxy == "u%251:p%20w%25@h", "old proxy login", proxy);
    expect(save(o).contains("\nProxy=u%%251:p%%20w%%25@h\n"), "old proxy login saved", proxy);
    load(o, "Proxy=:p@h\n");
    o.GetProfile("Proxy", proxy);
    expect(proxy == ":p@h", "no old login, Proxy kept", proxy);
    load(o, "Proxy=a:b@h\nProxyLogin=u\nProxyPass=p\n");
    o.GetProfile("Proxy", proxy);
    expect(proxy == "a:b@h", "a login in Proxy wins", proxy);
    load(o, "Proxy=socks5://\nProxyLogin=u\nProxyPass=p\n");
    o.GetProfile("Proxy", proxy);
    expect(proxy == "socks5://", "no proxy host, no login", proxy);

    load(o, "Port=81\nProxyPort=8080\nDos=3\n");
    expectInt(o, "Port", 81);
    expectInt(o, "Dos", 1);
    expectInt(o, "ISO9660", 1);

    // HTTraQt 1.4 ran these keys as the engine's defaults, whatever it showed.
    const char *const old = "BuildTopIndex=1\nCheckType=0\nUseHTTPProxyForFTP=0\nWordIndex=1\nNoQueryStrings=1\nRetry=0\n";
    load(o, old);
    expectInt(o, "CheckType", 1);
    expectInt(o, "UseHTTPProxyForFTP", 1);
    expectInt(o, "WordIndex", 0);
    expectInt(o, "NoQueryStrings", 0);
    expectInt(o, "Retry", -1);
    load(o, QByteArray(old) + "CheckType=2\n");
    expectInt(o, "CheckType", 2);
    load(o, QByteArray(old).mid(strlen("BuildTopIndex=1\n")));
    expectInt(o, "WordIndex", 1); // not an HTTraQt file
    expectInt(o, "Retry", 0);
    load(o, "ProxyPort=abc\n");
    expectInt(o, "Port", -1);
    load(o, "MaxConn=0.5\n");
    expect(cOptions::prOptions["MaxConn"].toDouble() == 0.5, "MaxConn=0.5 loads", cOptions::prOptions["MaxConn"].toString());
    expectArg(o, "MaxConn=0.5", "-%c0.5 ");
    expect(o.liveOptionArgs().contains("-%c0.5"), "MaxConn=0.5 live", o.liveOptionArgs().join(' '));
    expect(save(o).contains("\nMaxConn=0.5\n"), "MaxConn=0.5 saved", "");
    load(o, "MaxConn=2\n");
    expectArg(o, "MaxConn=2", "-%c2 ");
    expect(save(o).contains("\nMaxConn=2\n"), "MaxConn=2 saved", "");
    load(o, "MaxConn=0.0000001\n");
    expectArg(o, "MaxConn=0.0000001", "-%c0.0000001 ");
    const QString fltMax = "-%c340282346638528860000000000000000000000"; // FLT_MAX, as the engine reads no exponent
    load(o, "MaxConn=1e39\n");
    expectArg(o, "MaxConn=1e39", fltMax + " ");
    expect(o.liveOptionArgs().contains(fltMax), "MaxConn=1e39 live", o.liveOptionArgs().join(' '));
    o.initOptions();
    expectInt(o, "CheckType", 1);
    expectInt(o, "NoQueryStrings", 0);
    expectInt(o, "UseHTTPProxyForFTP", 1);
    expectInt(o, "WordIndex", 0);

    o.initOptions();
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    cOptions::prOptions["Footer"] = QString::fromUtf8("\xc3\xa9t\xc3\xa9");
    QByteArray global;
    {
        const QString globalPath = newPath();
        {
            QSettings s(globalPath, iniFormat);
            o.saveOptions(&s, true);
        }
        QFile g(globalPath);
        expect(g.open(QIODevice::ReadOnly), "read the global profile", globalPath);
        global = g.readAll();
    }
    expect(!global.contains("CurrentUrl") && global.contains("Charset=UTF-8\n")
           && global.contains(QByteArray("Footer=\xc3\xa9t\xc3\xa9\n")), "global settings", global);

    load(o, QByteArray(old) + "ProfileFormat=1\n");
    expectInt(o, "CheckType", 0);
    expectInt(o, "UseHTTPProxyForFTP", 0);
    expectInt(o, "WordIndex", 1);
    expectInt(o, "NoQueryStrings", 1);
}

// The name, the index and WACZ go out only with the WARC box.
template<typename Line> static void testWarcArgs(Line line)
{
    cOptions::prOptions["Warc"] = 1;
    cOptions::prOptions["WarcFile"] = QString(" arch ");
    cOptions::prOptions["WarcCdx"] = 1;
    cOptions::prOptions["Wacz"] = 1;
    QString l = line();
    expect(l.contains("--warc ") && l.contains("--warc-file arch ") && l.contains("--warc-cdx ") && l.contains("--wacz "),
           "WARC with name, index and WACZ", l);

    cOptions::prOptions["WarcCdx"] = 0;
    cOptions::prOptions["Wacz"] = 0;
    for (const char *bad : {"../arch", "a\\b", "c:x", "-x", "(none)", " "}) {
        cOptions::prOptions["WarcFile"] = QString(bad);
        l = line();
        expect(l.contains("--warc ") && !l.contains("--warc-file") && !l.contains("--warc-cdx") && !l.contains("--wacz"),
               "WARC alone, no name", QString(bad) + " in " + l);
    }

    cOptions::prOptions["Warc"] = 0;
    cOptions::prOptions["WarcFile"] = QString("arch");
    cOptions::prOptions["WarcCdx"] = 1;
    cOptions::prOptions["Wacz"] = 1;
    l = line();
    expect(!l.contains("--warc") && !l.contains("--wacz"), "nothing without the WARC box", l);
    cOptions::prOptions["WarcFile"] = QString();
    cOptions::prOptions["WarcCdx"] = 0;
    cOptions::prOptions["Wacz"] = 0;
}

// ProxyType adds the scheme to -P.
template<typename Line> static void testProxyArgs(cOptions &o, Line line)
{
    o.initOptions();
    cOptions::prOptions["Proxy"] = QString("u:p@h");
    cOptions::prOptions["Port"] = 3128;
    for (const auto &t : QList<QPair<int, QString> >({{0, "-P u:p@h:3128 "}, {1, "-P socks5://u:p@h:3128 "},
        {2, "-P connect://u:p@h:3128 "}, {9, "-P u:p@h:3128 "}})) {
        cOptions::prOptions["ProxyType"] = t.first;
        expect(line().contains(t.second), QString("ProxyType %1").arg(t.first), line());
    }
    o.initOptions();
}

// The connection and header boxes send a flag only away from the engine default.
template<typename Line> static void testNetArgs(cOptions &o, Line line)
{
    const char *flags[] = {"--check-cert", "--browser-headers", "--utf8-conversion", "--disable-compression",
                           "--protocol", "--mptcp", "--from", "--bind"};
    QString l = line();
    for (const char *f : flags) {
        expect(!l.contains(f), "default sends no flag", QString(f) + " in " + l);
    }

    const struct {
        const char *key;
        int value;
        const char *flag;
    } boxes[] = {{"CheckCert", 1, "--check-cert "}, {"NoCompression", 1, "--disable-compression "},
        {"BrowserHeaders", 0, "--browser-headers=0 "}, {"Utf8Conversion", 0, "--utf8-conversion=0 "}};
    expect(hts_check_option("--check-cert") == HTS_LIVE_OK, "the engine refuses --check-cert", "");
    for (const auto &b : boxes) {
        cOptions::prOptions[b.key] = b.value;
        l = line();
        for (const auto &other : boxes) {
            expect(l.contains(other.flag) == (&other == &b), QString("only ") + b.key, l);
        }
        o.initOptions();
    }

    cOptions::prOptions["CheckCert"] = 1;
    cOptions::prOptions["BrowserHeaders"] = 0;
    cOptions::prOptions["Utf8Conversion"] = 0;
    cOptions::prOptions["NoCompression"] = 1;
    cOptions::prOptions["IPVersion"] = 2; // IPv6 only
    cOptions::prOptions["Mptcp"] = 2; // off
    cOptions::prOptions["FromEmail"] = QString(" me@example.com ");
    cOptions::prOptions["BindAddress"] = QString(" host.example ");
    l = line();
    for (const char *arg : {"--check-cert ", "--browser-headers=0 ", "--utf8-conversion=0 ", "--disable-compression ",
                            "--protocol=6 ", "--mptcp=0 ", "--from me@example.com ", "--bind host.example "}) {
        expect(l.contains(arg), "flag sent", QString(arg) + "not in " + l);
    }

    cOptions::prOptions["IPVersion"] = 1;
    cOptions::prOptions["Mptcp"] = 1;
    l = line();
    expect(l.contains("--protocol=4 ") && l.contains("--mptcp ") && !l.contains("--mptcp=0"), "IPv4, MPTCP on", l);

    cOptions::prOptions["IPVersion"] = 3; // past the end of the list
    cOptions::prOptions["Mptcp"] = 3;
    l = line();
    expect(!l.contains("--protocol") && !l.contains("--mptcp"), "no flag for an unknown list entry", l);

    cOptions::prOptions["BindAddress"] = QString("::1");
    expect(line().contains("--bind ::1 "), "IPv6 bind address", "");
    for (const auto &b : boxes) {
        cOptions::prOptions[b.key] = -1; // saved as unset
    }
    l = line();
    for (const auto &b : boxes) {
        expect(!l.contains(b.flag), "-1 is unset", l);
    }

    // An empty value is fine, because it unsets the option.
    static const QRegularExpression valued("--(from|bind) [^ ]");
    const QString longest = QString("a").repeated(HTS_FROMEMAIL_MAXSIZE - 1);
    cOptions::prOptions["FromEmail"] = longest;
    expect(line().contains("--from " + longest + " "), "longest From address", "");
    for (const QString &bad : {QString("(none)"), QString(" "), QString("--x"), QString("a\tb"), QString("a\nb"),
                               QString(longest + "a"), QString("\u00e9").repeated(HTS_FROMEMAIL_MAXSIZE / 2)}) {
        cOptions::prOptions["FromEmail"] = bad;
        cOptions::prOptions["BindAddress"] = bad;
        l = line();
        expect(!l.contains(valued), "no --from or --bind value", QString(bad) + " in " + l);
    }

    o.initOptions();
}

// Each box sends its own flag and no other, and the defaults send none.
template<typename Line> static void testBoxArgs(cOptions &o, Line line)
{
    const struct {
        const char *key;
        const char *flag;
    } boxes[] = {{"KeepWww", "--keep-www-prefix "}, {"KeepSlashes", "--keep-double-slashes "},
        {"KeepQueryOrder", "--keep-query-order "}, {"MailIndex", "--mime-html "}, {"Changes", "--changes "}};
    o.initOptions();
    QString l = line();
    for (const auto &b : boxes) {
        expect(!l.contains(b.flag), "default sends no flag", QString(b.flag) + "in " + l);
    }
    for (const auto &b : boxes) {
        for (int on : {1, 2}) { // the engine reads any non-zero value as ticked
            cOptions::prOptions[b.key] = on;
            l = line();
            for (const auto &other : boxes) {
                expect(l.contains(other.flag) == (&other == &b), QString("only ") + b.key, l);
            }
        }
        cOptions::prOptions[b.key] = -1; // unset
        expect(!line().contains(b.flag), QString("-1 sends no flag: ") + b.key, line());
        o.initOptions();
    }
}

// Single-file, sitemap, pause and header values, as each engine path sends them.
template<typename Line> static void testPageArgs(cOptions &o, Line line)
{
    QString l = line();
    for (const char *f : {"--single-file", "--sitemap", "--pause", "-%X"}) {
        expect(!l.contains(f), "default sends no flag", QString(f) + " in " + l);
    }

    cOptions::prOptions["SingleFileMaxSize"] = QString(" 2048 ");
    cOptions::prOptions["SitemapUrl"] = QString("https://example.com/s.xml");
    expect(!line().contains("--single-file") && !line().contains("--sitemap"), "a cleared box sends no value", line());

    cOptions::prOptions["SingleFile"] = 1;
    l = line();
    expect(l.contains("--single-file ") && l.contains("--single-file-max-size 2048 "), "single file with size", l);
    for (const char *bad : {"0", "abc", "-5", "1.5", "+5"}) {
        cOptions::prOptions["SingleFileMaxSize"] = QString(bad);
        l = line();
        expect(l.contains("--single-file ") && !l.contains("--single-file-max-size"), QString("size ") + bad + " dropped", l);
    }

    cOptions::prOptions["Sitemap"] = 1;
    l = line();
    expect(l.contains("--sitemap-url https://example.com/s.xml ") && !l.contains("--sitemap "), "sitemap address", l);
    for (const char *bad : {"", " ", "file:///etc/passwd", "-x"}) {
        cOptions::prOptions["SitemapUrl"] = QString(bad);
        l = line();
        expect(l.contains("--sitemap ") && !l.contains("--sitemap-url"), QString("sitemap address '") + bad + "' probes", l);
    }

    const struct {
        const char *value;
        const char *arg;
    } pauses[] = {{"5", "--pause 5 "}, {" 2:8 ", "--pause 2:8 "}, {"0.5:1.5", "--pause 0.5:1.5 "}, {"86400", "--pause 86400 "},
        {"1.125:2", "--pause 1.125:2 "},
        {"8:2", nullptr}, {"86401", nullptr}, {"86400.0000000000072", nullptr}, {"abc", nullptr}, {"1:", nullptr}};
    for (const auto &p : pauses) {
        cOptions::prOptions["PauseFiles"] = QString(p.value);
        l = line().simplified() + ' '; // the engine sends the value untrimmed
        expect(p.arg != nullptr ? l.contains(p.arg) : !l.contains("--pause"), QString("pause '") + p.value + "'", l);
    }

    cOptions::prOptions["OtherHeaders"] = QString("X-A: 1\r\n\n  X-B: 2 \n");
    l = line();
    expect(l.count("-%X") == 2 && l.contains("-%X X-A: 1 -%X X-B: 2 "), "one -%X per non-blank line", l);

    o.initOptions();
}

// Each engine path sends the language, referer, Retry-After cap, query keys and host aliases.
template<typename Line> static void testTextArgs(cOptions &o, Line line)
{
    o.selectedLang = "fr";
    o.initOptions();
    QString l = line();
    expect(l.count("-%l") == 1 && l.contains("-%l fr, en, * "), "the UI language by default", l);
    for (const char *f : {"-%R", "--max-retry-after", "--strip-query", "--host-alias", "--cookies-file"}) {
        expect(!l.contains(f), "default sends no flag", QString(f) + " in " + l);
    }

    cOptions::prOptions["AcceptLanguage"] = QString("de, en, *");
    l = line();
    expect(l.count("-%l") == 1 && l.contains("-%l de, en, * "), "the profile language wins", l);
    cOptions::prOptions["AcceptLanguage"] = QString("  ");
    l = line();
    expect(!l.contains("-%l"), "a blank language sends none, as in WinHTTrack", l);
    for (const QPair<const char *, const char *> &c : QList<QPair<const char *, const char *> >({{"cs", "cs"},
        {"zh", "zh-CN"}, {"zh_TW", "zh-TW"}, {"pt_BR", "pt-BR"}, {"uk", "uk"}, {"de", "de"}, {"en", "en"}})) {
        o.selectedLang = c.first;
        o.initOptions();
        l = line();
        const QString want = QString(c.second) == "en" ? QString("-%l en, * ") : QString("-%l ") + c.second + ", en, * ";
        expect(l.count("-%l") == 1 && l.contains(want), "a catalog code becomes a language tag", l);
    }
    o.selectedLang = "";
    o.initOptions();
    expect(line().contains("-%l en, * "), "no UI language sends English", line());
    o.selectedLang = "fr";
    o.initOptions();

    cOptions::prOptions["DefaultReferer"] = QString("https://example.com/from");
    expect(line().contains("-%R https://example.com/from "), "referer", line());
    cOptions::prOptions["DefaultReferer"] = QString("-x");
    expect(!line().contains("-%R"), "a referer starting with '-' is dropped", line());

    const struct {
        const char *value;
        const char *arg;
    } waits[] = {{"0", "--max-retry-after 0 "}, {" 120 ", "--max-retry-after 120 "}, {"3600", "--max-retry-after 3600 "},
        {"00007", "--max-retry-after 00007 "},
        {"3601", nullptr}, {"99999999999", nullptr}, {"-1", nullptr}, {"abc", nullptr}, {"1.5", nullptr}};
    for (const auto &w : waits) {
        cOptions::prOptions["MaxRetryAfter"] = QString(w.value);
        l = line();
        expect(w.arg != nullptr ? l.contains(w.arg) : !l.contains("--max-retry-after"), QString("Retry-After '") + w.value + "'", l);
    }

    cOptions::prOptions["StripQuery"] = QString("sid,utm_source");
    expect(line().contains("--strip-query sid,utm_source "), "strip query", line());

    expect(!line().contains("--accept"), "Automatic rows send no --accept", line());
    cOptions::prOptions["AcceptDocument"] = QString("text/html");
    cOptions::prOptions["AcceptEmbed"] = QString("*/*");
    l = line();
    expect(l.contains("--accept document=text/html ") && l.contains("--accept embed=*/* "), "the first and last kinds", l);
    cOptions::prOptions["AcceptDocument"] = QString();
    cOptions::prOptions["AcceptEmbed"] = QString();
    cOptions::prOptions["AcceptImage"] = QString(" image/png ");
    cOptions::prOptions["AcceptDefault"] = QString("text/html");
    l = line();
    expect(l.count("--accept") == 2 && l.contains("--accept image=image/png ") && l.contains("--accept text/html "),
           "one --accept per row, the kind first", l);
    for (const char *bad : {"image=text/html", "document=text/html"}) {
        cOptions::prOptions["AcceptDefault"] = QString(bad);
        expect(line().count("--accept") == 1, "the Default row cannot name a kind", line());
    }
    cOptions::prOptions["AcceptDefault"] = QString("imagex=y");
    expect(line().contains("--accept imagex=y "), "a word that is not a kind is a Default value", line());
    cOptions::prOptions["AcceptDefault"] = QString("image");
    expect(line().contains("--accept image "), "a kind with no '=' is a Default value", line());
    cOptions::prOptions["AcceptDefault"] = QString(" text/plain ");
    expect(line().contains("--accept text/plain "), "the Default row is trimmed", line());
    cOptions::prOptions["AcceptDefault"] = QString(HTS_ACCEPT_MAXSIZE, 'z');
    expect(!line().contains("--accept zzz"), "a too long Default row is dropped", line());
    cOptions::prOptions["AcceptDefault"] = QString();
    cOptions::prOptions["AcceptImage"] = QString("a\tb");
    cOptions::prOptions["AcceptEmbed"] = QString(HTS_ACCEPT_MAXSIZE, 'x');
    cOptions::prOptions["AcceptFont"] = QString(HTS_ACCEPT_MAXSIZE - 1, 'y');
    l = line();
    expect(l.count("--accept") == 1 && l.contains("--accept font=yyy"), "a row with a tab or too long is dropped", l);
    cOptions::prOptions["AcceptFont"] = QString();
    cOptions::prOptions["AcceptImage"] = QString(" x\u3000\r\n");
    cOptions::prOptions["AcceptStyle"] = QString("x\v");
    l = line();
    expect(l.count("--accept") == 1 && l.contains(QString("--accept image=x\u3000")), "only blank, tab, CR and LF are trimmed", l);
    for (const char *k : {"AcceptImage", "AcceptEmbed", "AcceptFont", "AcceptStyle"}) {
        cOptions::prOptions[k] = QString();
    }

    cOptions::prOptions["HostAlias"] = QString("www2.example.com,m.example.com=example.com\r\n  old.example.org = example.org \r\nbad/path=example.net\n");
    l = line();
    expect(l.count("--host-alias") == 2 && l.contains("--host-alias www2.example.com,m.example.com=example.com ")
           && l.contains("--host-alias old.example.org=example.org "), "one --host-alias per valid rule", l);

    cOptions::prOptions["CookiesFile"] = QString("/home/me/cookies.txt");
    expect(!line().contains("--cookies-file"), "the chosen cookies file is not sent", line());
    o.cookiesJar = "/w/my proj/hts-cache/cookies.txt";
    l = line();
    expect(l.count("--cookies-file") == 1 && l.contains("--cookies-file /w/my proj/hts-cache/cookies.txt "), "the copy is sent", l);
    o.cookiesJar.clear();

    o.initOptions();
}

static QStringList engineArgs(cOptions &o, int action)
{
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/ http://example.org/");
    return o.engineArguments(action);
}

// A count glued into an option cluster must not carry an option letter.
static void testGluedNumbers(cOptions &o)
{
    static const QRegularExpression vOption("^-[^-]*V");

    for (const char *key : {"Depth", "MaxConn", "Sockets"}) {
        for (const char *value : {"3V", "3V x"}) { // a string skips the loader's number check
            o.initOptions();
            cOptions::prOptions[key] = QString(value);
            const QStringList a = engineArgs(o, 0);
            expect(!a.isEmpty() && a.indexOf(vOption) < 0, QString("%1=%2").arg(key, value), a.join('|'));
        }
    }

    load(o, "Depth=3\n");
    const QString kept = engineArgs(o, 0).join('|');
    expect(kept.contains(QRegularExpression("\\|-[^-|]*r3")), "Depth=3 is kept", kept);
}


// WinHTTrack runs Retry=0 with no retries, and an empty Retry with the engine default.
static void testRetryZero(cOptions &o)
{
    load(o, "Retry=0\n");
    expectInt(o, "Retry", 0);
    expect(save(o).contains("\nRetry=0\n"), "Retry=0 saved", save(o));
    const QString zero = engineArgs(o, 0).join('|');
    expect(zero.contains(QRegularExpression("\\|-[^-|]*R0")), "Retry=0 gives -R0", zero);
    expect(o.liveOptionArgs().contains("-R0"), "Retry=0 live", o.liveOptionArgs().join(' '));
    httrackp *opt = liveOpt(o);
    expect(opt->retry == 0, "Retry=0 applied", liveFields(opt));
    hts_free_opt(opt);

    load(o, "Retry=\n");
    expectInt(o, "Retry", -1);
    expect(save(o).contains("\nRetry=\n"), "empty Retry saved", save(o));
    const QString unset = engineArgs(o, 0).join('|');
    expect(!unset.contains(QRegularExpression("\\|-[^-|]*R")), "empty Retry gives no -R", unset);
    httrackp *def = hts_create_opt();
    opt = liveOpt(o);
    expect(opt->retry == def->retry, "empty Retry live default", liveFields(opt));
    hts_free_opt(opt);
    hts_free_opt(def);
}


// Does a WinHTTrack pause past 2^31 bytes load, save and reach the engine whole?
static void testPastInt(cOptions &o)
{
    load(o, "MaxWait=4000000000\n");
    expect(cOptions::prOptions["MaxWait"].toLongLong() == 4000000000LL, "MaxWait=4000000000 loads", cOptions::prOptions["MaxWait"].toString());
    expect(save(o).contains("\nMaxWait=4000000000\n"), "MaxWait=4000000000 saves", save(o));
    expect(engineArgs(o, 0).contains("-G4000000000"), "MaxWait=4000000000 is sent", engineArgs(o, 0).join('|'));
    expect(o.liveOptionArgs().contains("-G4000000000"), "MaxWait=4000000000 is sent to a running mirror", o.liveOptionArgs().join(' '));
    load(o, "BuildTopIndex=1\nMaxWait=0\n"); // HTTraQt 1.4 saved an unset pause as 0
    expect(cOptions::prOptions["MaxWait"].typeId() == QMetaType::LongLong && cOptions::prOptions["MaxWait"].toLongLong() == -1,
           "a 1.4 unset pause stays 64 bits", cOptions::prOptions["MaxWait"].typeName());
    expect(save(o).contains("\nMaxWait=\n"), "an unset pause saves empty", save(o));
}


// WinHTTrack sends a typed 0 limit, and HTTraQt 1.4 saved an unset limit as 0.
static void testLimitsZero(cOptions &o)
{
    static const char *const limits[][2] = {{"TimeOut", "-T"}, {"RateOut", "-J"}, {"MaxWait", "-G"}, {"MaxTime", "-E"},
        {"MaxLinks", "-#L"}, {"MaxAll", "-M"}, {"MaxRate", "-A"}, {"MaxConn", "-%c"}
    };

    for (const auto &l : limits) {
        const QString key = l[0], flag = l[1];
        const bool mb = cOptions::prOptions[key].typeId() == QMetaType::Double;
        const bool live = o.liveOptionKeys().contains(key);
        auto sent = [&o, &flag](const QString & value) {
            return engineArgs(o, 0).contains(flag + value);
        };
        auto unset = [&o, &flag]() {
            return engineArgs(o, 0).indexOf(QRegularExpression("^" + QRegularExpression::escape(flag) + "\\d")) < 0;
        };

        o.initOptions();
        cOptions::prOptions[key] = mb ? QVariant(0.0) : QVariant(0);
        expect(save(o).contains(QByteArray("\n" + key.toUtf8() + "=0\n")), key + " typed 0 saved", save(o));
        expect(sent("0"), key + " typed 0 sent", engineArgs(o, 0).join('|'));
        expect(!live || o.liveOptionArgs().contains(flag + "0"), key + " typed 0 live", o.liveOptionArgs().join(' '));

        o.initOptions();
        cOptions::prOptions[key] = mb ? QVariant(-1.0) : QVariant(-1);
        expect(save(o).contains(QByteArray("\n" + key.toUtf8() + "=\n")), key + " empty saved", save(o));
        expect(unset(), key + " empty not sent", engineArgs(o, 0).join('|'));

        load(o, (key + "=0\n").toUtf8());
        expect(sent("0"), key + " WinHTTrack 0 sent", engineArgs(o, 0).join('|'));

        load(o, ("BuildTopIndex=1\n" + key + "=0\n").toUtf8());
        expect(cOptions::prOptions[key].toInt() == -1, key + " 1.4 0 unset", cOptions::prOptions[key].toString());
        expect(unset(), key + " 1.4 0 not sent", engineArgs(o, 0).join('|'));
    }

    load(o, "TimeOut=0\nRateOut=0\n");
    httrackp *opt = liveOpt(o);
    expect(opt->timeout == 0 && opt->rateout == 0, "TimeOut=0 and RateOut=0 applied", liveFields(opt));
    hts_free_opt(opt);
    o.initOptions();
}


// The engine builds the options, and HTTraQt adds the action, the URLs and the paths.
static void testEngineArgs(cOptions &o)
{
    o.selectedLang = "de";
    o.initOptions();
    o.currentWorkDir = "/w";
    o.currentProject = "my proj";
    cOptions::prOptions["Build"] = 14;
    cOptions::prOptions["BuildString"] = QString("%h/%n.%t");
    cOptions::prOptions["Proxy"] = QString("proxy.example");
    cOptions::prOptions["Port"] = 3128;
    cOptions::prOptions["WildCardFilters"] = QString("+*.zip -V touch\n-*.exe");
    cOptions::prOptions["Footer"] = QString("50% \"off\"");

    QStringList a = engineArgs(o, 0);
    const QString all = a.join('|');
    expect(a.mid(0, 5) == QStringList({"-q", "-%i", "-w", "http://example.com/", "http://example.org/"}), "head", all);
    expect(all.contains("|-N|%h/%n.%t|") && all.contains("|-P|proxy.example:3128|") && all.contains("|-%F|50% \"off\"|")
           && all.contains("|--cache=2|"), "engine options", all);
    expect(all.contains("|+*.zip|-*.exe|") && !all.contains("touch") && !all.contains("-V"), "filters", all);
    cOptions::prOptions["Footer"] = QString("a\tb\x01" "c\x1f\r\nd\x7f");
    expect(engineArgs(o, 0).join('|').contains("|-%F|a b c   d\x7f|"), "footer on one line", engineArgs(o, 0).join('|'));
    cOptions::prOptions["Footer"] = QString("50% \"off\"");
    cOptions::prOptions["WildCardFilters"] = QString(QString(QChar(0xFEFF)) + "-V touch");
    a = engineArgs(o, 0);
    expect(a.contains(QChar(0xFEFF) + QString("-V")) && !a.contains("-V"), "U+FEFF stays in a filter word", a.join('|'));
    cOptions::prOptions["WildCardFilters"] = QString("-P other.example:8080");
    expect(!engineArgs(o, 0).join('|').contains("other.example"), "an option in the filters is dropped", engineArgs(o, 0).join('|'));
    cOptions::prOptions["WildCardFilters"] = QString("+*.zip -V touch\n-*.exe");
    expect(all.contains("|-%l|de, en, *|") && all.endsWith("|-O|/w/my proj/"), "tail", all);
    expect(o.cmdArgumentsOptions(0).contains("\"/w/my proj/\""), "quoted path", o.cmdArgumentsOptions(0));
    o.currentProject.clear();
    expect(!engineArgs(o, 0).contains("-O"), "no project sends no -O", engineArgs(o, 0).join('|'));
    o.currentProject = "my proj";

    a = engineArgs(o, 5); // continue
    expect(a.contains("-i") && a.contains("-C1") && !a.join(' ').contains("--cache"), "continue", a.join('|'));
    cOptions::prOptions["WildCardFilters"] = QString("-News/* +*.zip");
    a = engineArgs(o, 2); // separate files
    expect(a.contains("-g") && !a.contains("-N") && !a.contains("%h/%n.%t") && a.contains("-News/*"),
           "-g drops -N", a.join('|'));
    a = engineArgs(o, 1);
    expect(!a.contains("-q") && a.contains("-W"), "-W asks the user", a.join('|'));
    a = engineArgs(o, 4);
    expect(a.contains("--testlinks") && !a.contains("-!"), "test links", a.join('|'));

    cOptions::prOptions["Proxy"] = QString(" proxy.example ");
    cOptions::prOptions["BrowserID"] = QString();
    a = engineArgs(o, 0);
    expect(a.join('|').contains("|-P|proxy.example:3128|") && !a.contains("-F"), "trimmed proxy, engine agent",
           a.join('|'));

    // The engine would cut this line, maybe inside a rule.
    cOptions::prOptions["WildCardFilters"] = QString("+*.zip ").repeated(5000);
    expect(engineArgs(o, 0).isEmpty(), "huge filter list refused", "");
    const QString kept = QString("WildCardFilters=") + QString("x").repeated(31999 - 16);
    cOptions::prOptions["WildCardFilters"] = kept.mid(16);
    expect(!engineArgs(o, 0).isEmpty(), "31999-byte line kept", "");
    cOptions::prOptions["WildCardFilters"] = QString("+*.zip");
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/x ").repeated(2000);
    expect(o.engineArguments(0).size() > 2000, "URLs are not in the profile line", "");

    o.selectedLang = "en";
    o.initOptions();
    cOptions::prOptions["BuildTopIndex"] = 0;
    cOptions::prOptions["MaxAll"] = -1.0;
    cOptions::prOptions["MaxConn"] = -1.0;
    cOptions::prOptions["TimeOut"] = -1;
    cOptions::prOptions["Depth"] = -1;
    cOptions::prOptions["Sockets"] = 3;
    cOptions::prOptions["CurrentUrl"] = QString("http://a.example/\nhttp://b.example/");
    a = o.engineArguments(3);
    const QString mirror = a.join('|');
    expect(a.contains("-%i0") && a.contains("-Y") && a.contains("--mirrorlinks") && a.contains("http://b.example/")
           && mirror.contains("|-%l|en, *|"), "action 3", mirror);
    expect(!mirror.contains("|-M") && !mirror.contains("|-%c") && !mirror.contains("|-T") && !mirror.contains("|-r"),
           "-1 leaves the engine default", mirror);
    expect(o.maxProgressRows == 3, "maxProgressRows", QString::number(o.maxProgressRows));
    cOptions::prOptions["CurrentUrl"] = QString();
    cOptions::prOptions["CurrentURLList"] = QString("/tmp/my list.txt");
    expect(o.engineArguments(0).join('|').contains("|-%L|/tmp/my list.txt|"), "URL list alone", "");
    cOptions::prOptions["CurrentURLList"] = QString();

    testWarcArgs([&o]() -> QString { return engineArgs(o, 0).join(' ') + ' '; });
    testNetArgs(o, [&o]() -> QString { return engineArgs(o, 0).join(' ') + ' '; });
    testProxyArgs(o, [&o]() -> QString { return engineArgs(o, 0).join(' ') + ' '; });
    testPageArgs(o, [&o]() -> QString { return engineArgs(o, 0).join(' ') + ' '; });
    testBoxArgs(o, [&o]() -> QString { return engineArgs(o, 0).join(' ') + ' '; });
    testTextArgs(o, [&o]() -> QString { return engineArgs(o, 0).join(' ') + ' '; });

    cOptions::prOptions["CurrentUrl"] = QString(" ");
    expect(o.engineArguments(0).isEmpty() && o.cmdArgumentsOptions(0).isEmpty(), "no URL", "");
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    expect(o.engineArguments(7).isEmpty() && o.engineArguments(-1).isEmpty(), "bad action", "");

    o.initOptions(); // a new project gets the engine's agent and footer, and WinHTTrack's rules
    a = engineArgs(o, 0);
    expect(a.join('|').contains("|-F|" HTS_DEFAULT_USER_AGENT "|") && a.join('|').contains("|-%F|" HTS_DEFAULT_FOOTER "|")
           && a.contains("+*.webp") && a.contains("+*.woff2") && a.contains("+*.webm"), "new-project defaults", a.join('|'));
    cOptions::prOptions["Footer"] = QString(HTS_NOPARAM);
    expect(engineArgs(o, 0).join('|').contains("|-%F||"), "no footer", engineArgs(o, 0).join('|'));
}

// Does a WinHTTrack project keep the agent it holds in UserID?
static void testUserAgent(cOptions &o)
{
    load(o, "UserID=MyAgent/1.0\n");
    QString a = engineArgs(o, 0).join('|');
    expect(a.contains("|-F|MyAgent/1.0|"), "WinHTTrack agent sent", a);
    expect(cOptions::prOptions["BrowserID"].toString() == "MyAgent/1.0", "WinHTTrack agent shown",
           cOptions::prOptions["BrowserID"].toString());
    QByteArray ini = save(o);
    expect(ini.contains("UserID=MyAgent/1.0\n"), "WinHTTrack agent saved", ini);

    load(o, "BrowserName=Mozilla\nBrowserID=Mozilla/4.5 (%%s)\nosID=Win98\nUserID=Mozilla/4.5 (Win98)\n");
    a = engineArgs(o, 0).join('|');
    expect(a.contains("|-F|Mozilla/4.5 (Win98)|"), "HTTraQt agent sent", a);
    expect(cOptions::prOptions["BrowserID"].toString() == "Mozilla/4.5 (%s)" && cOptions::prOptions["osID"].toString() == "Win98",
           "HTTraQt agent kept", cOptions::prOptions["BrowserID"].toString());
    ini = save(o);
    expect(ini.contains("BrowserID=Mozilla/4.5 (%%s)\n") && ini.contains("UserID=Mozilla/4.5 (Win98)\n"), "HTTraQt agent saved", ini);

    load(o, "BrowserID=Foo/%%s\nosID=X\n");
    a = engineArgs(o, 0).join('|');
    expect(a.contains("|-F|Foo/X|"), "agent without UserID kept", a);
    o.initOptions();
}

static void testOsDefault(cOptions &o)
{
#if defined(Q_OS_WIN)
    const QString os = "Windows NT 10.0; Win64; x64";
#elif defined(Q_OS_MACOS)
    const QString os = "Macintosh; Intel Mac OS X 10_15_7";
#else
    const QString os = "X11; Linux x86_64";
#endif
    o.initOptions();
    expect(cOptions::prOptions["osID"].toString() == os, "new project OS", cOptions::prOptions["osID"].toString());
    cOptions::prOptions["BrowserID"] = QString("Mozilla/5.0 (%s)");
    QString a = engineArgs(o, 0).join('|');
    expect(a.contains("|-F|Mozilla/5.0 (" + os + ")|"), "new project OS sent", a);

    load(o, "BrowserID=Mozilla/5.0 (%%s)\nosID=X11; U; Linux i686; I\n");
    expect(cOptions::prOptions["osID"].toString() == "X11; U; Linux i686; I", "saved OS kept",
           cOptions::prOptions["osID"].toString());
    a = engineArgs(o, 0).join('|');
    expect(a.contains("|-F|Mozilla/5.0 (X11; U; Linux i686; I)|"), "saved OS sent", a);
    o.initOptions();
}

static void testGetProfile(cOptions &o)
{
    o.initOptions();
    // GetProfile() reads a missing key as 0, so check that each default exists.
    for (const QPair<const char *, QVariant> &d : QList<QPair<const char *, QVariant> >({{"CheckCert", 0},
        {"NoCompression", 0}, {"IPVersion", 0}, {"Mptcp", 0}, {"BrowserHeaders", 1}, {"Utf8Conversion", 1},
        {"FromEmail", QString()}, {"BindAddress", QString()}, {"KeepWww", 0}, {"KeepSlashes", 0},
        {"KeepQueryOrder", 0}, {"MailIndex", 0}, {"Changes", 0}, {"ProxyType", 0}})) {
        expect(cOptions::prOptions.value(d.first, QVariant(QMetaType(QMetaType::QByteArray))) == d.second, "default", d.first);
    }
    expectInt(o, "Depth", -1);
    expectInt(o, "Test", 0);
    expectInt(o, "NoSuchOption", 0);
    expectMB(o, "MaxRate", -1);
    expectMB(o, "NoSuchOption", -1);

    cOptions::prOptions["Sockets"] = QString("6");
    expectInt(o, "Sockets", 6);
    cOptions::prOptions["Sockets"] = QString("garbage");
    expectInt(o, "Sockets", 0);
    cOptions::prOptions["MaxHtml"] = QString("garbage");
    expectMB(o, "MaxHtml", -1);
    cOptions::prOptions["MaxHtml"] = QString("2.5");
    expectMB(o, "MaxHtml", 2.5);
}

// Do new projects start as WinHTTrack's, while saved projects keep their values?
static void testDefaults(cOptions &o)
{
    o.initOptions();
    expectInt(o, "Near", 0);
    expectInt(o, "NoExternalPages", 0);
    expectInt(o, "Log", 1);
    expectInt(o, "PrimaryScan", 3);
    expectInt(o, "Port", -1);
    expectInt(o, "Sockets", -1);
    expectInt(o, "ExtDepth", -1);
    const QByteArray fresh = save(o);
    expect(fresh.contains("\nPort=\n") && fresh.contains("\nSockets=\n") && fresh.contains("\nExtDepth=\n"),
           "new project leaves Port, Sockets and ExtDepth empty", fresh);

    const QByteArray old = "Near=1\nNoExternalPages=1\nLog=0\nPrimaryScan=4\nPort=21\nSockets=8\nExtDepth=0\n";
    load(o, old);
    expectInt(o, "Near", 1);
    expectInt(o, "NoExternalPages", 1);
    expectInt(o, "Log", 0);
    expectInt(o, "PrimaryScan", 4);
    expectInt(o, "Port", 21);
    expectInt(o, "Sockets", 8);
    expectInt(o, "ExtDepth", 0);
    const QByteArray resaved = save(o);
    expect(resaved.contains("\nPort=21\n") && resaved.contains("\nSockets=8\n") && resaved.contains("\nExtDepth=0\n"),
           "saved project keeps its values", resaved);

    // Guard: an empty value, as WinHTTrack writes, must not parse to 0.
    load(o, "Port=\nSockets=\nExtDepth=\n");
    expectInt(o, "Port", -1);
    expectInt(o, "Sockets", -1);
    expectInt(o, "ExtDepth", -1);
}

// Does each option appear once, with a default of its type, and is every live option in the table?
static void testSpecs(cOptions &o)
{
    static const QMap<OptionType, int> metaType = {
        {OptionType::Int, QMetaType::Int}, {OptionType::LongLong, QMetaType::LongLong},
        {OptionType::Megabytes, QMetaType::Double}, {OptionType::Rate, QMetaType::Double},
        {OptionType::Text, QMetaType::QString},
    };
    QSet<QString> keys;

    for (const OptionSpec &spec : optionSpecs()) {
        expect(!keys.contains(spec.key), "each option appears once", spec.key);
        keys.insert(spec.key);
        expect(spec.def.typeId() == metaType.value(spec.type), "the default has the option's type", spec.key);
        expect(optionSpec(spec.key) == &spec, "optionSpec() finds the option", spec.key);
    }

    expect(optionSpec("NoSuchOption") == nullptr && !cOptions::defaultOption("NoSuchOption").isValid(),
           "an unknown key has no spec and no default", "NoSuchOption");
    expect(cOptions::defaultOption("AcceptLanguage") == "en, *", "the default Accept-Language is English, then any",
           cOptions::defaultOption("AcceptLanguage").toString());

    // Only the limits HTTraQt 1.4 saved as 0 read 0 as unset.
    load(o, "BuildTopIndex=1\nMaxHtml=0\nMaxOther=0\nSockets=0\nDepth=0\n");

    for (const char *key : {"MaxHtml", "MaxOther", "Sockets", "Depth"}) {
        expect(cOptions::prOptions.value(key).toDouble() == 0, "a 1.4 profile keeps 0", key);
    }

    o.initOptions();
    cOptions::prOptions["Proxy"] = " x ";
    cOptions::prOptions["Category"] = " x ";
    const QByteArray saved = save(o);
    expect(saved.contains("\nProxy=x\n") && saved.contains("\nCategory= x \n"), "only Proxy loses its blanks", saved);
    o.initOptions();
    for (const QString &k : o.liveOptionKeys()) {
        expect(optionSpec(k) != nullptr, "a live option is in the table", k);
    }
}

int main()
{
    QTemporaryDir dir;
    tmpDir = &dir;
    iniFormat = QSettings::registerFormat("ini", readWIniFile, writeWIniFile);

    cOptions o;
    testGetProfile(o);
    testRoundTrip(o);
    testSave(o);
    testHostile(o);
    testClear(o);
    testArgs(o);
    testRounding(o);
    testLive(o);
    testWiniText(o);
    testCodec();
    testWiniCharset();
    testKeys(o);
    testEngineArgs(o);
    testRetryZero(o);
    testLimitsZero(o);
    testPastInt(o);
    testGluedNumbers(o);
    testDefaults(o);
    testUserAgent(o);
    testOsDefault(o);
    testSpecs(o);

    return failures != 0;
}
