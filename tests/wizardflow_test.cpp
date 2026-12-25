// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the wizard against WinHTTrack: Back then Next keeps the URLs, Cancel goes back to the welcome page,
// only Finish saves the project, and Cancel, "save settings only" and Finish start a fresh wizard.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"
#include "translator.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets
enum Step {
    ToProject, NameAbandoned, TypeUrl, BackToProject, NextAgain, CancelOnOptions, CheckCancelled,
    NameOld, TypeSavedUrl, SaveOnly, CheckSaved, CheckFreshProject, CheckFinished, Done
};

HTTraQt *app;
int step = ToProject;
QElapsedTimer sinceStep;
QString base;
const QString abandonedUrl = "http://127.0.0.1:1/abandoned";
const QString savedUrl = "http://127.0.0.1:1/saved";

[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: step %d: %s\n", step, why);
    std::fflush(nullptr);
    std::_Exit(1);
}

void next()
{
    step++;
    sinceStep.restart();
}

void click(QAbstractButton *button)
{
    QTimer::singleShot(0, button, &QAbstractButton::click);
}

QComboBox *projectName()
{
    return app->widgets[NewProject]->findChild<QComboBox *>("comboProjName");
}

QTextEdit *urlBox()
{
    return app->widgets[Options]->findChild<QTextEdit *>("textEdit");
}

bool saved(const char *project)
{
    return QFile::exists(base + "/" + project + "/hts-cache/winprofile.ini") || QFile::exists(base + "/" + project + ".whtt");
}

QComboBox *action()
{
    return app->widgets[Options]->findChild<QComboBox *>("comboAction");
}

int near()
{
    int n = -1;
    app->GetProfile("Near", n);
    return n;
}

/// Fails unless the wizard is back on a fresh welcome page.
void checkFresh(const char *why)
{
    if (app->currentTab != Start || near() != 0
            || !app->widgets[Confirm]->findChild<QRadioButton *>("radioStart")->isChecked()) {
        fail(why);
    }
}

void tick()
{
    if (sinceStep.elapsed() > 30000) {
        fail("timed out");
    }

    buttonPanel *buttons = app->buttonsWidget;

    switch (step) {
    case ToProject:
        click(buttons->nextButton);
        next();
        break;

    case NameAbandoned:
        if (app->currentTab == NewProject) {
            if (buttons->stopButton->text() != cTranslator::translate(_CANCEL)) {
                fail("the project page has no Cancel");
            }

            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            projectName()->setEditText("abandoned");
            click(buttons->nextButton);
            next();
        }

        break;

    case TypeUrl:
        if (app->currentTab == Options) {
            app->currentWorkDir = base;
            urlBox()->setText(abandonedUrl);
            action()->setCurrentIndex(1);
            app->SetProfile("Near", 1);
            click(buttons->backButton);
            next();
        }

        break;

    case BackToProject:
        if (app->currentTab == NewProject) {
            if (saved("abandoned")) {
                fail("the project was saved before Finish");
            }

            click(buttons->nextButton);
            next();
        }

        break;

    case NextAgain:
        if (app->currentTab == Options) {
            if (urlBox()->toPlainText().trimmed() != abandonedUrl || near() != 1) {
                fail("Back then Next lost the URL or the options");
            }

            if (buttons->stopButton->text() != cTranslator::translate(_CANCEL)) {
                fail("the URL page has no Cancel");
            }

            click(buttons->stopButton);
            next();
        }

        break;

    case CancelOnOptions:
        if (app->currentTab == Start) {
            next();
        } else if (sinceStep.elapsed() > 3000) {
            fail("Cancel did not go back to the welcome page");
        }

        break;

    case CheckCancelled:
        checkFresh("Cancel kept the options");

        if (saved("abandoned")) {
            fail("Cancel left a saved project");
        }

        click(buttons->nextButton);
        next();
        break;

    case NameOld:
        if (app->currentTab == NewProject) {
            if (!projectName()->currentText().isEmpty()) {
                fail("Cancel kept the project name");
            }

            if (projectName()->findText("old") < 0) {
                fail("the project page does not list the old project");
            }

            projectName()->setEditText("old");
            click(buttons->nextButton);
            next();
        }

        break;

    case TypeSavedUrl:
        if (app->currentTab == Options) {
            if (!urlBox()->toPlainText().isEmpty() || action()->currentIndex() != 0) {
                fail("Cancel kept the URLs or the action");
            }

            app->currentWorkDir = base;
            urlBox()->setText(savedUrl);
            app->SetProfile("Near", 1);
            click(buttons->nextButton);
            next();
        }

        break;

    case SaveOnly:
        if (app->currentTab == Confirm) {
            if (buttons->stopButton->text() != cTranslator::translate(_CANCEL)) {
                fail("the confirm page has no Cancel");
            }

            if (QFile::exists(base + "/old.whtt")) {
                fail("the old project was saved before Finish");
            }

            app->widgets[Confirm]->findChild<QRadioButton *>("radioSave")->setChecked(true);
            click(buttons->nextButton);
            next();
        }

        break;

    case CheckSaved:
        if (app->currentTab == Start) {
            QFile profile(base + "/old/hts-cache/winprofile.ini");

            if (!profile.open(QIODevice::ReadOnly) || !profile.readAll().contains(savedUrl.toUtf8())
                    || !QFile::exists(base + "/old.whtt")) {
                fail("\"save settings only\" did not save the project");
            }

            checkFresh("\"save settings only\" kept the options");
            click(buttons->nextButton);
            next();
        }

        break;

    case CheckFreshProject:
        if (app->currentTab == NewProject) {
            if (!projectName()->currentText().isEmpty()) {
                fail("\"save settings only\" kept the project name");
            }

            app->SetProfile("Near", 1);
            app->activatePage(Final);
            click(buttons->nextButton);
            next();
        }

        break;

    case CheckFinished:
        if (app->currentTab == Start) {
            checkFresh("Finish kept the options");
            next();
        }

        break;

    default:
        break;
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    base = QCoreApplication::applicationDirPath() + "/wizardflow-base";
    QDir(base).removeRecursively();
    QFile old(base + "/old/hts-cache/winprofile.ini");

    if (!QDir().mkpath(base + "/old/hts-cache") || !old.open(QIODevice::WriteOnly) || old.write("Category=Old\n") < 0) {
        fail("cannot write the old project");
    }

    old.close();

    app = new HTTraQt(0, Qt::Window);
    app->show();
    sinceStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [] {
        tick();

        if (step == Done) {
            std::printf("wizardflow: all checks passed\n");
            std::fflush(stdout);
            std::_Exit(0); // the main window is not torn down
        }
    });
    timer.start(100);
    qapp.exec();
    fail("the app quit too early");
}
