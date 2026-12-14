// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QTemporaryDir>
#include "resourcedirs.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

int main()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "temporary folder");
    const QString app = tmp.path() + "/HTTraQt.app/Contents";
    const QString macos = app + "/MacOS";
    expect(QDir().mkpath(macos), "mkpath MacOS");

    // A bare executable folder: lang/ beside it is found, help/ is not.
    expect(QDir().mkpath(macos + "/lang"), "mkpath MacOS/lang");
    const QStringList roots = resourceRoots(macos);
    expect(QDir(findResourceDir(roots, "lang")) == QDir(macos + "/lang"), "lang/ beside the executable");
    expect(findResourceDir(QStringList() << macos, "help").isEmpty(), "missing help/ gives an empty string");

    // The bundle's Resources/ wins over the executable folder.
    expect(QDir().mkpath(app + "/Resources/lang"), "mkpath Resources/lang");
    expect(QDir().mkpath(app + "/Resources/help"), "mkpath Resources/help");
    expect(QDir(findResourceDir(roots, "lang")) == QDir(app + "/Resources/lang"), "lang/ from Resources");
    expect(QDir(findResourceDir(roots, "help")) == QDir(app + "/Resources/help"), "help/ from Resources");
    expect(findResourceDir(roots, "lang").endsWith("/"), "the result ends with a slash");

    if (failures == 0) {
        std::printf("resourcedirs: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
