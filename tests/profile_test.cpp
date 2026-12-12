// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QFile>
#include <QTemporaryDir>
#include "options.h"
#include "wini.h"

static int failures = 0;
static QSettings::Format iniFormat;
static QTemporaryDir *tmpDir;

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

static void expectFloat(cOptions &o, const char *name, double expected)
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
    f.open(QIODevice::WriteOnly);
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
    f.open(QIODevice::ReadOnly);
    return f.readAll();
}

static void expectArg(cOptions &o, const char *what, const QString &arg, bool present = true)
{
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    const QString argv = o.cmdArgumentsOptions(0);
    expect(argv.contains(arg) == present, what, QString("%1 %2 in %3").arg(arg, present ? "missing" : "found", argv));
}

// Byte limits must come back exact after load, save and on the command line.
static void testRoundTrip(cOptions &o)
{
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

// A hostile value must not give a negative or wrapped number on the command line.
static void testHostile(cOptions &o)
{
    for (const char *line : {"MaxAll=inf\n", "MaxAll=nan\n", "MaxAll=-inf\n"}) {
        load(o, line);
        expectFloat(o, "MaxAll", -1);
        expectArg(o, line, "-M", false);
    }

    load(o, "MaxRate=4294967296\n");
    expectArg(o, "MaxRate=4294967296", "-A2147483647 ");
    load(o, "MaxAll=99999999999999999999\n");
    expectArg(o, "MaxAll=99999999999999999999", "-M9007199254740992 ");
    load(o, "MaxHtml=99999999999999999999\nMaxOther=99999999999999999999\n");
    expectArg(o, "huge MaxHtml and MaxOther", "-m9007199254740992,9007199254740992 ");

    load(o, "MaxRate=abc\n");
    expectFloat(o, "MaxRate", -1);
    load(o, "MaxAll=0\n");
    expectFloat(o, "MaxAll", 0);
    expect(save(o).contains("MaxAll=0\n"), "MaxAll=0", "not saved back as 0");
}

// The options dialog stores -1.0 for a limit the user clears.
static void testClear(cOptions &o)
{
    load(o, "MaxAll=123456789\n");
    cOptions::prOptions["MaxAll"] = -1.0;
    const QByteArray ini = save(o);
    expect(ini.contains("MaxAll=\n"), "cleared MaxAll", "not saved as empty");
    load(o, ini);
    expectArg(o, "cleared MaxAll", "-M", false);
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

    httrackp *opt = hts_create_opt();
    o.getOptStruct(opt);
    expect(opt->maxsite == 1048576, "maxsite", QString::number(opt->maxsite));
    expect(opt->maxfile_html == 2621440, "maxfile_html", QString::number(opt->maxfile_html));
    expect(opt->maxfile_nonhtml == 262144, "maxfile_nonhtml", QString::number(opt->maxfile_nonhtml));
    expect(opt->maxrate == 524288, "maxrate", QString::number(opt->maxrate));
    hts_free_opt(opt);
}

int main()
{
    QTemporaryDir dir;
    tmpDir = &dir;
    iniFormat = QSettings::registerFormat("ini", readWIniFile, writeWIniFile);

    cOptions o;
    o.initOptions();

    expectInt(o, "Depth", -1);
    expectInt(o, "Test", 0);
    expectInt(o, "NoSuchOption", 0);
    expectFloat(o, "MaxRate", -1);
    expectFloat(o, "NoSuchOption", -1);

    cOptions::prOptions["Sockets"] = QString("6");
    expectInt(o, "Sockets", 6);
    cOptions::prOptions["Sockets"] = QString("garbage");
    expectInt(o, "Sockets", 0);
    cOptions::prOptions["MaxHtml"] = QString("garbage");
    expectFloat(o, "MaxHtml", -1);
    cOptions::prOptions["MaxHtml"] = QString("2.5");
    expectFloat(o, "MaxHtml", 2.5);

    testRoundTrip(o);
    testSave(o);
    testHostile(o);
    testClear(o);
    testArgs(o);

    return failures != 0;
}
