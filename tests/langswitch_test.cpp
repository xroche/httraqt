// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The main window must load Qt's translation for the GUI language at startup and swap it on a switch.

#include <algorithm>
#include <cstdio>
#include <functional>
#include <memory>
#include <QActionGroup>
#include <QApplication>
#include <QFile>
#include <QMessageBox>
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
static QStringList warnings;

static void keepWarnings(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    if (type == QtWarningMsg) {
        warnings << msg;
    }
}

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

// The system locale if it speaks @p language, else @p fallback. LC_ALL sets it on Linux only.
static QString systemOr(QLocale::Language language, const char *fallback)
{
    return QLocale::system().language() == language ? QLocale::system().name() : QString(fallback);
}

static void expectLocale(const QWidget *window, const QString &want, const char *when)
{
    if (QLocale().name() != want || window->locale().name() != want) {
        std::printf("FAIL: %s: the locale is %s and the window's %s, want %s\n", when, qPrintable(QLocale().name()),
                    qPrintable(window->locale().name()), qPrintable(want));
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

// Returns the language of the language menu's checked entry.
static QString checkedLanguage(HTTraQt *app)
{
    for (QActionGroup *group : app->findChildren<QActionGroup *>()) {
        const QList<QAction *> acts = group->actions();

        if (group->checkedAction() != nullptr
                && std::any_of(acts.begin(), acts.end(), [](const QAction *a) { return a->data().toString() == "English"; })) {
            return group->checkedAction()->data().toString();
        }
    }

    return QString();
}

// Triggers the Preferences item and gives its list to @p answer. Returns false when no list opened.
static bool answerList(HTTraQt *app, const std::function<void(QInputDialog *)> &answer)
{
    auto seen = std::make_shared<bool>(false);
    QTimer::singleShot(0, app, [seen, answer] {
        QWidget *modal = QApplication::activeModalWidget();

        if (QInputDialog *d = qobject_cast<QInputDialog *>(modal)) {
            *seen = true;
            answer(d);
        } else if (QDialog *other = qobject_cast<QDialog *>(modal)) {
            other->reject(); // a stray dialog must not hang the test
        }
    });
    app->macPrefsAct->trigger();
    QCoreApplication::processEvents();
    return *seen;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    qputenv("LC_ALL", "de_AT.UTF-8"); // German keeps the system's Austrian formats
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
    expectLocale(app, systemOr(QLocale::German, "de_DE"), "startup in Deutsch");
    QWidget other;

    if (cOptions::prOptions["AcceptLanguage"].toString() != "de, en, *") {
        std::printf("FAIL: the default Accept-Language is '%s'\n", qPrintable(cOptions::prOptions["AcceptLanguage"].toString()));
        failures++;
    }

    pick(app, "English");
    expectQt("Cancel", 0, "switch to English");
    expectLocale(app, systemOr(QLocale::English, "en_US"), "switch to English");
    expectLocale(&other, systemOr(QLocale::English, "en_US"), "a second window, switch to English");
    const QString ready = app->statusBar()->currentMessage();
    pick(app, "Deutsch");
    expectQt("Abbrechen", 1, "switch back to Deutsch");

    if (ready != "Ready" || app->statusBar()->currentMessage() != app->translate(_READY) || app->translate(_READY) == ready) {
        std::printf("FAIL: the status bar says '%s', then '%s' after a switch\n", qPrintable(ready),
                    qPrintable(app->statusBar()->currentMessage()));
        failures++;
    }

    // The macOS Preferences item offers the same list, on the current language, and switches through the menu.
    QString offered;
    bool listed = answerList(app, [&offered](QInputDialog *d) {
        offered = d->textValue();
        d->setTextValue("English");
        d->reject();
    });

    if (!listed || offered != "Deutsch" || app->currentLang != "Deutsch" || checkedLanguage(app) != "Deutsch") {
        std::printf("FAIL: Cancel on the Preferences list offered '%s' and left '%s'\n", qPrintable(offered), qPrintable(app->currentLang));
        failures++;
    }

    expectQt("Abbrechen", 1, "Cancel on the Preferences list");
    listed = answerList(app, [](QInputDialog *d) {
        d->setTextValue("English");
        d->accept();
    });

    if (!listed || app->currentLang != "English" || checkedLanguage(app) != "English") {
        std::printf("FAIL: OK on the Preferences list left '%s', menu on '%s'\n", qPrintable(app->currentLang),
                    qPrintable(checkedLanguage(app)));
        failures++;
    }

    expectQt("Cancel", 0, "the Preferences item picks English");

    // Cmd+, still fires under a modal dialog on macOS, where a second dialog would stack on it.
    bool stacked = true;
    {
        QDialog busy(app);
        QTimer::singleShot(0, app, [&] {
            stacked = answerList(app, [](QInputDialog *d) {
                d->reject();
            });
            busy.reject();
        });
        busy.exec();
    }

    if (stacked) {
        std::printf("FAIL: the Preferences item opened its list over a modal dialog\n");
        failures++;
    }

    // A catalog of our own, so the names cannot stay English by chance.
    const QString names = tmp.filePath("names.txt");
    QFile namesFile(names);

    if (!namesFile.open(QIODevice::WriteOnly) || namesFile.write("Hours\nTest-Stunden\nProjects\nTest-Projekte\n"
                                                                            "Type a new project name, \\r\\nor select existing project to update/resume\nTest-Name\n") <= 0) {
        std::printf("FAIL: cannot write the test catalog\n");
        return 1;
    }

    namesFile.close();

    for (auto &c : app->catalogs) {
        if (c.fileBase == "Deutsch") {
            c.engineFile = names;
        }
    }

    pick(app, "Deutsch");
    QWidget *hours = app->findChild<QWidget *>("labelHH");

    if (hours == nullptr || hours->accessibleName() != "Test-Stunden" || app->dirView->accessibleName() != "Test-Projekte") {
        std::printf("FAIL: after a switch the hours field is named '%s' and the project list '%s'\n",
                    hours ? qPrintable(hours->accessibleName()) : "(none)", qPrintable(app->dirView->accessibleName()));
        failures++;
    }

    pick(app, "English");

    // Only a language without a Qt catalog warns.
    qInstallMessageHandler(keepWarnings);
    pick(app, "Deutsch");
    pick(app, "English");
    const QStringList quiet = warnings;
    pick(app, "Francais");

    for (auto &c : app->catalogs) {
        c.engineFile = tmp.filePath("missing.txt");
    }

    app->getLangTable();
    expectQt("Cancel", 0, "a failed engine load");
    expectLocale(app, systemOr(QLocale::English, "en_US"), "a failed engine load");
    qInstallMessageHandler(nullptr);

    if (!quiet.isEmpty() || warnings != QStringList() << "httraqt: no Qt catalog for fr, so Qt's own texts stay in English") {
        std::printf("FAIL: the Qt catalog warnings are '%s'\n", qPrintable(warnings.join("' '")));
        failures++;
    }

    // A catalog that fails to load warns, and English replaces it in the GUI and the menu.
    for (auto &c : app->catalogs) {
        if (c.fileBase == "Deutsch") {
            c.engineFile = names;
        }
    }

    app->activatePage(1); // before the switch, so only the switch can translate the name's hint
    pick(app, "Deutsch");
    const QWidget *name = app->findChild<QWidget *>("comboProjName");

    if (name == nullptr || name->accessibleDescription() != "Test-Name") {
        std::printf("FAIL: after a switch the empty project name asks '%s'\n", name ? qPrintable(name->accessibleDescription()) : "(none)");
        failures++;
    }

    QStringList boxes;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [&boxes] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << box->text() + (box->icon() == QMessageBox::Warning ? " (warning)" : "");
            box->accept();
        }
    });
    answer.start(20);
    pick(app, "Francais");
    answer.stop();
    const QWidget *hoursNow = app->findChild<QWidget *>("labelHH");

    expectQt("Cancel", 0, "a failed catalog");

    if (boxes != QStringList(QString(cTranslator::engText[_LANGFILE_FAILED]) + " (warning)") || app->currentLang != "English"
            || checkedLanguage(app) != "English" || hoursNow == nullptr || hoursNow->accessibleName() != "Hours") {
        std::printf("FAIL: a failed catalog gave the boxes '%s' and left %s, checked %s\n", qPrintable(boxes.join("' '")),
                    qPrintable(app->currentLang), qPrintable(checkedLanguage(app)));
        failures++;
    }

    delete app;

    if (failures == 0) {
        std::printf("langswitch: all passed\n");
    }

    return failures ? 1 : 0;
}
