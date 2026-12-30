// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTranslator>
#include "qtcatalog.h"
#include "qmwriter.h"

using qmwriter::qt;

static int failures = 0;

static void expectEq(const QString &got, const QString &want, const QString &what)
{
    if (got != want) {
        std::printf("FAIL: %s: got '%s', want '%s'\n", qPrintable(what), qPrintable(got), qPrintable(want));
        failures++;
    }
}

static void write(const QString &path, const QByteArray &source, const QString &translation)
{
    if (!qmwriter::write(path, source, translation)) {
        std::printf("FAIL: cannot write %s\n", qPrintable(path));
        failures++;
    }
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    expectEq(qtLocaleName("zh_TW"), "zh_TW", "zh_TW");
    expectEq(qtLocaleName("pt_BR"), "pt_BR", "pt_BR");
    expectEq(uiLocale("fr", QLocale("fr_CA")).name(), "fr_CA", "French on a Canadian French system");
    expectEq(uiLocale("de", QLocale("fr_CA")).name(), "de_DE", "German on a French system");
    expectEq(uiLocale("pt", QLocale("en_US")).name(), "pt_PT", "Portuguese on an English system");
    expectEq(uiLocale("zh_TW", QLocale("zh_CN")).name(), "zh_TW", "Traditional Chinese on a Simplified system");

    QTemporaryDir tmp;
    const QDir dir(tmp.path());
    write(dir.filePath("qtbase_de.qm"), "Cancel", "Abbrechen");
    write(dir.filePath("qt_de.qm"), "Cancel", "qt_de must lose to qtbase_de");
    write(dir.filePath("qtbase_fr.qm"), "Close", "Fermer");
    write(dir.filePath("qt_pt_PT.qm"), "Open", "Abrir");
    write(dir.filePath("qtbase_zh_CN.qm"), "Save", QString::fromUtf8("\xe4\xbf\x9d\xe5\xad\x98"));
    QFile bad(dir.filePath("qtbase_ro.qm"));

    if (!bad.open(QIODevice::WriteOnly) || bad.write("not a catalog") < 0) {
        std::printf("FAIL: cannot write %s\n", qPrintable(bad.fileName()));
        failures++;
    }

    bad.close();
    setQtTranslationsDir(tmp.path());

    // Each switch must leave only the new language's translator.
    const struct {
        const char *iso;
        bool installed;
        const char *cancel, *close, *open, *save;
    } steps[] = {
        {"de", true, "Abbrechen", "Close", "Open", "Save"},
        {"fr", true, "Cancel", "Fermer", "Open", "Save"},
        {"pt", true, "Cancel", "Close", "Abrir", "Save"},
        {"zh", true, "Cancel", "Close", "Open", "\xe4\xbf\x9d\xe5\xad\x98"},
        {"ro", false, "Cancel", "Close", "Open", "Save"}, // a broken file loads nothing
        {"de", true, "Abbrechen", "Close", "Open", "Save"}, // back after a failed switch
        {"en", false, "Cancel", "Close", "Open", "Save"}, // Qt ships no English file
    };

    for (const auto &s : steps) {
        const QString at = QString("after ") + s.iso;

        if (setQtTranslation(s.iso) != s.installed) {
            std::printf("FAIL: setQtTranslation(%s) returned %d\n", s.iso, !s.installed);
            failures++;
        }

        if (app.findChildren<QTranslator *>().size() != (s.installed ? 1 : 0)) {
            std::printf("FAIL: %s: %d translators exist\n", qPrintable(at), int(app.findChildren<QTranslator *>().size()));
            failures++;
        }

        expectEq(qt("Cancel"), QString::fromUtf8(s.cancel), at + " Cancel");
        expectEq(qt("Close"), QString::fromUtf8(s.close), at + " Close");
        expectEq(qt("Open"), QString::fromUtf8(s.open), at + " Open");
        expectEq(qt("Save"), QString::fromUtf8(s.save), at + " Save");
    }

    // A missing translations folder removes the old translation.
    setQtTranslation("de");
    setQtTranslationsDir(dir.filePath("missing"));

    if (setQtTranslation("de") || qt("Cancel") != "Cancel") {
        std::printf("FAIL: a missing folder kept a translation\n");
        failures++;
    }

    if (failures == 0) {
        std::printf("qtcatalog: all passed\n");
    }

    return failures ? 1 : 0;
}
