// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QFile>
#include <QTemporaryDir>
#include "options.h"
#include "wini.h"

static int failures = 0;

static void expectFloat(cOptions &o, const char *name, float expected)
{
    float f = 12345;
    o.GetProfile(name, f);

    if (f != expected) {
        std::printf("FAIL: %s = %g, expected %g\n", name, f, expected);
        failures++;
    }
}

int main()
{
    const QSettings::Format fmt = QSettings::registerFormat("ini", readWIniFile, writeWIniFile);
    QTemporaryDir dir;
    const QString path = dir.filePath("winprofile.ini");

    {
        cOptions o;
        o.initOptions();
        cOptions::prOptions["MaxHtml"] = 2.5f;
        cOptions::prOptions["MaxOther"] = 0.25f;
        cOptions::prOptions["MaxAll"] = 4096.0f;
        QSettings s(path, fmt);
        o.saveOptions(&s, false);
    }

    // WinHTTrack stores these limits in bytes, and an unset one as an empty value.
    QFile f(path);
    f.open(QIODevice::ReadOnly);
    const QByteArray ini = f.readAll();

    for (const char *line : {"MaxHtml=2621440\n", "MaxOther=262144\n", "MaxAll=4294967296\n", "MaxRate=\n"}) {
        if (!ini.contains(line)) {
            std::printf("FAIL: winprofile.ini lacks %s", line);
            failures++;
        }
    }

    // A new path, because QSettings would serve the first one from its in-process cache.
    const QString copy = dir.filePath("copy.ini");
    QFile::copy(path, copy);
    cOptions::prOptions.clear();
    cOptions o;
    QSettings s(copy, fmt);
    o.loadOptions(&s);
    expectFloat(o, "MaxHtml", 2.5f);
    expectFloat(o, "MaxOther", 0.25f);
    expectFloat(o, "MaxAll", 4096.0f);
    expectFloat(o, "MaxRate", -1);

    return failures != 0;
}
