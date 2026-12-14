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
    const QString contents = tmp.path() + "/HTTraQt.app/Contents";
    const QString macos = contents + "/MacOS";
    const QString resources = macos + "/../Resources";
    expect(QDir().mkpath(macos), "mkpath MacOS");

    const QStringList roots = resourceRoots(macos);
    expect(roots.indexOf(resources) == 0, "the bundle comes first");
    expect(roots.indexOf("/usr/share/httraqt") > 0, "/usr/share is searched");
    expect(roots.indexOf("/usr/local/share/httraqt") > 0, "/usr/local is searched");
    expect(roots.indexOf(macos) == roots.size() - 1, "the executable folder comes last");

    // Search only the two temporary roots, so an httraqt installed on the host cannot interfere.
    const QStringList local = QStringList() << resources << macos;
    expect(QDir().mkpath(macos + "/lang"), "mkpath MacOS/lang");
    expect(QDir(findResourceDir(local, "lang")) == QDir(macos + "/lang"), "lang/ beside the executable");
    expect(findResourceDir(local, "help").isEmpty(), "missing help/ gives an empty string");

    expect(QDir().mkpath(contents + "/Resources/lang"), "mkpath Resources/lang");
    expect(QDir().mkpath(contents + "/Resources/help"), "mkpath Resources/help");
    expect(QDir(findResourceDir(local, "lang")) == QDir(contents + "/Resources/lang"), "lang/ from Resources");
    expect(QDir(findResourceDir(local, "help")) == QDir(contents + "/Resources/help"), "help/ from Resources");
    expect(findResourceDir(local, "lang").endsWith("/"), "the result ends with a slash");

    if (failures == 0) {
        std::printf("resourcedirs: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
