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
#include <QStandardPaths>
#include "httraqt.h"
#include "resourcedirs.h"
#include "usersettings.h"

static int failures = 0;

// Opens a main window, then picks English in its menu in a running event loop.
static void runWindow(QApplication &qapp, const char *phase, const QString &saved)
{
    QStringList boxes;
    QTimer watch;
    QObject::connect(&watch, &QTimer::timeout, &watch, [&boxes]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << box->text();
            box->reject();
        }
    });
    watch.start(20);

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    QStringList offered;
    QAction *english = nullptr;

    for (QActionGroup *group : app->findChildren<QActionGroup *>()) {
        for (QAction *a : group->actions()) {
            if (a->data().toString() == "English") {
                english = a;

                for (QAction *l : group->actions()) {
                    offered << l->data().toString() + (l->isChecked() ? "*" : "");
                }
            }
        }
    }

    if (offered != QStringList("English*")) {
        std::printf("FAIL: %s: the language menu offers '%s', want only a checked English\n", phase, qPrintable(offered.join(",")));
        failures++;
    }

    app->writeGUISettings();

    if (userSettings().value("LANGUAGE").toString() != saved) {
        std::printf("FAIL: %s: the saved language is not '%s'\n", phase, qPrintable(saved));
        failures++;
    }

    app->show();

    if (english) {
        QTimer::singleShot(100, english, &QAction::trigger);
    }

    QTimer::singleShot(300, &qapp, &QApplication::quit);
    qapp.exec();
    watch.stop();

    for (const QString &b : boxes) {
        std::printf("FAIL: %s: a box: %s\n", phase, qPrintable(b));
        failures++;
    }

    if (cTranslator::translate(_LANGUAGE) != cTranslator::engText[_LANGUAGE]) {
        std::printf("FAIL: %s: the language label is not the built-in English\n", phase);
        failures++;
    }

    delete app;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;
    const bool empty = argc > 1 && std::strcmp(argv[1], "empty") == 0;

    setLangRoots(QStringList() << (empty ? tmp.path() : tmp.filePath("missing")));
    userSettings().setValue("LANGUAGE", "Deutsch");
    runWindow(qapp, "saved Deutsch", "Deutsch");

    userSettings().remove("LANGUAGE");
    runWindow(qapp, "first start", "English");

    if (failures == 0) {
        std::printf("langfallback: all passed\n");
    }

    return failures ? 1 : 0;
}
