// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The main window must load Qt's translation for the GUI language at startup and swap it on a switch.

#include <cstdio>
#include <QActionGroup>
#include <QApplication>
#include <QInputDialog>
#include <QSettings>
#include <QStatusBar>
#include <QTimer>
#include <QTemporaryDir>
#include <QTranslator>
#include <QStandardPaths>
#include "httraqt.h"
#include "usersettings.h"
#include "qtcatalog.h"
#include "qmwriter.h"

static int failures = 0;

static void expectQt(const QString &want, int translators, const char *when)
{
    const QString got = qmwriter::qt("Cancel");
    const int count = int(qApp->findChildren<QTranslator *>().size());

    if (got != want || count != translators) {
        std::printf("FAIL: %s: Cancel is '%s' with %d translators, want '%s' with %d\n", when, qPrintable(got), count,
                    qPrintable(want), translators);
        failures++;
    }
}

static void pick(HTTraQt *app, const QString &language)
{
    for (QActionGroup *group : app->findChildren<QActionGroup *>()) {
        for (QAction *a : group->actions()) {
            if (a->data().toString() == language) {
                a->trigger();
                return;
            }
        }
    }

    std::printf("FAIL: no %s entry in the language menu\n", qPrintable(language));
    failures++;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;

    if (!qmwriter::write(tmp.filePath("qtbase_de.qm"), "Cancel", "Abbrechen")) {
        std::printf("FAIL: cannot write the German Qt catalog\n");
        return 1;
    }

    setQtTranslationsDir(tmp.path());
    userSettings().setValue("LANGUAGE", "Deutsch");
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->setLangGUI();

    if (app->currentLang != "Deutsch") {
        std::printf("FAIL: the GUI language is %s\n", qPrintable(app->currentLang));
        return 1;
    }

    expectQt("Abbrechen", 1, "startup in Deutsch");

    if (cOptions::prOptions["AcceptLanguage"].toString() != "de, en, *") {
        std::printf("FAIL: the default Accept-Language is '%s'\n", qPrintable(cOptions::prOptions["AcceptLanguage"].toString()));
        failures++;
    }

    pick(app, "English");
    expectQt("Cancel", 0, "switch to English");
    const QString ready = app->statusBar()->currentMessage();
    pick(app, "Deutsch");
    expectQt("Abbrechen", 1, "switch back to Deutsch");

    if (ready != "Ready" || app->statusBar()->currentMessage() != app->translate(_READY) || app->translate(_READY) == ready) {
        std::printf("FAIL: the status bar says '%s', then '%s' after a switch\n", qPrintable(ready),
                    qPrintable(app->statusBar()->currentMessage()));
        failures++;
    }

    // The macOS Preferences item offers the same list, on the current language, and switches the same way.
    QString offered;
    QTimer::singleShot(0, app, [&offered] {
        if (QInputDialog *d = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) {
            offered = d->textValue();
            d->setTextValue("English");
            d->accept();
        }
    });
    app->languageAct->trigger();

    if (offered != "Deutsch" || app->currentLang != "English") {
        std::printf("FAIL: the Preferences item offered '%s' and left '%s'\n", qPrintable(offered), qPrintable(app->currentLang));
        failures++;
    }

    expectQt("Cancel", 0, "the Preferences item picks English");

    for (auto &c : app->catalogs) {
        c.engineFile = tmp.filePath("missing.txt");
    }

    app->getLangTable();
    expectQt("Cancel", 0, "a failed engine load");

    delete app;

    if (failures == 0) {
        std::printf("langswitch: all passed\n");
    }

    return failures ? 1 : 0;
}
