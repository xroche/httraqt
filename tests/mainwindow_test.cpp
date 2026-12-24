// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the main window against WinHTTrack: the Quit question, File > New, the accelerators and no toolbar.
// With the argument "start", the window is closed on the welcome page instead.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTimer>
#include <QToolBar>
#include "httraqt.h"
#include "buttonPanel.h"

namespace
{
enum Page { Start, NewProject, Options }; // order of HTTraQt::widgets
enum Step {
    NewOnStart, CheckNewOnStart, ToNewProject, NewOnNewProject, BackToNewProject, CloseOnNewProject, AnswerNo,
    ToOptions, NewOnOptions, CloseOnOptions
};

HTTraQt *app;
int step = NewOnStart;
QElapsedTimer sinceStep;
QString spawned; // a second program creates this file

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

QMessageBox *question()
{
    return qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
}

void clickNext()
{
    QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
}

void tick(const QString &base)
{
    if (sinceStep.elapsed() > 30000) {
        fail("timed out");
    }

    switch (step) {
    case NewOnStart:
        app->newProjAct->trigger();
        next();
        break;

    case CheckNewOnStart:
        if (sinceStep.elapsed() >= 1500) {
            if (QFile::exists(spawned) || app->currentTab != Start) {
                fail("New on the welcome page did not reuse the window");
            }

            clickNext();
            next();
        }

        break;

    case ToNewProject:
        if (app->currentTab == NewProject) {
            app->newProjAct->trigger();
            next();
        }

        break;

    case NewOnNewProject:
        if (app->currentTab != Start) {
            fail("New before a project is open did not go back to the welcome page");
        }

        clickNext();
        next();
        break;

    case BackToNewProject:
        if (app->currentTab == NewProject) {
            QTimer::singleShot(0, app, &QWidget::close);
            next();
        }

        break;

    case CloseOnNewProject:
        if (QMessageBox *q = question()) {
            q->button(QMessageBox::No)->click();
            next();
        } else if (sinceStep.elapsed() >= 3000) {
            fail("Quit in the middle of the wizard did not ask");
        }

        break;

    case AnswerNo:
        if (app->currentTab != NewProject || QFile::exists(spawned)) {
            fail("No did not keep the window, or New started a second program");
        }

        app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
        app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("mainwindow");
        clickNext();
        next();
        break;

    case ToOptions:
        if (app->currentTab == Options) {
            app->newProjAct->trigger();
            next();
        }

        break;

    case NewOnOptions:
        if (QFile::exists(spawned)) {
            QTimer::singleShot(0, app, &QWidget::close);
            next();
        } else if (sinceStep.elapsed() >= 10000) {
            fail("New with a project open did not start a second program");
        }

        break;

    case CloseOnOptions:
        if (question() != nullptr) {
            fail("Quit on the URL page asked");
        }

        break;

    default:
        break;
    }
}

void checkWindow()
{
    if (app->modifyOptAct->shortcut() != QKeySequence(Qt::CTRL | Qt::Key_M)) {
        fail("Modify options has no Ctrl+M");
    }

    if (app->loadDefOptAct->shortcut() != QKeySequence(Qt::CTRL | Qt::Key_L)) {
        fail("Load default options has no Ctrl+L");
    }

    if (!app->findChildren<QToolBar *>().isEmpty()) {
        fail("the window has a toolbar");
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    const QByteArray child = qgetenv("MAINWINDOW_TEST_SPAWNED");

    // File > New starts this same program, which only reports that it ran.
    if (!child.isEmpty()) {
        QFile f(QString::fromLocal8Bit(child));
        return f.open(QIODevice::WriteOnly) ? 0 : 1;
    }

    QApplication qapp(argc, argv);
    const bool closeOnStart = argc > 1 && QByteArray(argv[1]) == "start";
    const QString base = QCoreApplication::applicationDirPath() + "/mainwindow-base" + (closeOnStart ? "-start" : "");
    QDir(base).removeRecursively();
    QDir().mkpath(base);
    spawned = base + "/spawned";
    qputenv("MAINWINDOW_TEST_SPAWNED", QFile::encodeName(spawned));

    app = new HTTraQt(0, Qt::Window);
    app->show();
    checkWindow();
    sinceStep.start();
    QTimer timer;

    if (closeOnStart) {
        step = CloseOnOptions; // the same check: the app must quit and never ask
        QTimer::singleShot(0, app, &QWidget::close);
        QObject::connect(&timer, &QTimer::timeout, [] {
            if (question() != nullptr) {
                fail("Quit on the welcome page asked");
            }

            if (sinceStep.elapsed() > 10000) {
                fail("Quit on the welcome page did not quit");
            }
        });
    } else {
        QObject::connect(&timer, &QTimer::timeout, [base] {
            tick(base);
        });
    }

    timer.start(100);
    qapp.exec();

    if (step != CloseOnOptions) {
        fail("the app quit too early");
    }

    std::printf("mainwindow: all checks passed\n");
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
