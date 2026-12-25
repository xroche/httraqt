// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Without engine catalogs, the main window must start without a box, in the built-in English.
// The argument "empty" gives an empty catalog folder, anything else a missing one.

#include <cstdio>
#include <cstring>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QMessageBox>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include "httraqt.h"
#include "resourcedirs.h"

static int failures = 0;

static void fail(const char *what)
{
    std::printf("FAIL: %s\n", what);
    failures++;
}

int main(int argc, char *argv[])
{
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;
    const bool empty = argc > 1 && std::strcmp(argv[1], "empty") == 0;

    setLangRoots(QStringList() << (empty ? tmp.path() : tmp.filePath("missing")));
    QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt").setValue("LANGUAGE", "Deutsch");

    QStringList boxes;
    QTimer watch;
    QObject::connect(&watch, &QTimer::timeout, [&boxes]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << box->text();
            box->reject();
        }
    });
    watch.start(20);

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    watch.stop();

    for (const QString &b : boxes) {
        std::printf("FAIL: a box at startup: %s\n", qPrintable(b));
        failures++;
    }

    QStringList offered;

    for (QActionGroup *group : app->findChildren<QActionGroup *>()) {
        for (QAction *a : group->actions()) {
            if (a->data().toString() == "English") {
                for (QAction *l : group->actions()) {
                    offered << l->data().toString() + (l->isChecked() ? "*" : "");
                }
            }
        }
    }

    if (offered != QStringList("English*")) {
        std::printf("FAIL: the language menu offers '%s', want only a checked English\n", qPrintable(offered.join(",")));
        failures++;
    }

    if (cTranslator::translate(_LANGUAGE) != cTranslator::engText[_LANGUAGE]) {
        fail("the language label is not the built-in English");
    }

    app->writeGUISettings();

    if (QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt").value("LANGUAGE").toString() != "Deutsch") {
        fail("the saved language was overwritten");
    }

    delete app;

    if (failures == 0) {
        std::printf("langfallback: all passed\n");
    }

    return failures ? 1 : 0;
}
