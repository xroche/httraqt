// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The URL page's action combo: when it becomes Update, when Next refuses Continue, and its description.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm }; // order of HTTraQt::widgets
enum Action { Download, Questions, GetFiles, Sites, TestLinks, Continue, Update };

HTTraQt *app;
QString boxText; // the text of the last message box closed

[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: %s\n", why);
    std::fflush(nullptr);
    std::_Exit(1);
}

QComboBox *combo()
{
    return app->widgets[Options]->findChild<QComboBox *>("comboAction");
}

QString description()
{
    return app->widgets[Options]->findChild<QLabel *>("label03_2")->text();
}

void makeProject(const QString &base, const QString &name, bool cache)
{
    if (!QDir().mkpath(base + "/" + name + "/hts-cache")) {
        fail("cannot create the project");
    }

    QFile f(base + "/" + name + "/hts-cache/new.zip");

    if (cache && !f.open(QIODevice::WriteOnly)) {
        fail("cannot create the cache");
    }
}

// Opens the URL page of @p name with @p action, then goes to the confirm page.
void openAndNext(const QString &base, const QString &name, int action)
{
    app->currentWorkDir = base;
    app->currentProject = name;
    app->currentTab = Start;
    combo()->setCurrentIndex(action);
    app->activatePage(Options);
    app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText("http://example.com/");
    boxText.clear();
    app->activatePage(Confirm);
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    app = new HTTraQt(0, Qt::Window);
    app->show();

    QTimer clicker;
    QObject::connect(&clicker, &QTimer::timeout, [] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxText = box->text();
            box->buttons().first()->click();
        }
    });
    clicker.start(50);

    QTimer::singleShot(0, app, [] {
        const QString base = QCoreApplication::applicationDirPath() + "/actionpage-base";
        QDir(base).removeRecursively();
        makeProject(base, "cached", true);
        makeProject(base, "empty", false);

        for (int action : {Questions, GetFiles, TestLinks}) {
            openAndNext(base, "cached", action);

            if (combo()->currentIndex() != action) {
                fail("a cached project changed an action other than Download");
            }
        }

        openAndNext(base, "cached", Download);

        if (combo()->currentIndex() != Update || app->currentTab != Confirm) {
            fail("Download on a cached project did not become Update");
        }

        if (description() != app->translate(_MOD06)) {
            fail("the description did not follow the action the program set");
        }

        app->currentWorkDir = base;
        app->currentProject = "empty";
        app->currentTab = Start;
        app->activatePage(Options);
        combo()->setCurrentIndex(Continue);
        app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText("http://example.com/");
        boxText.clear();
        app->activatePage(Confirm);

        if (app->currentTab != Options) {
            fail("Next continued a project with no cache");
        }

        if (boxText != app->translate(_CANTFIND)) {
            fail("no message said there is no cache");
        }

        std::printf("actionpage: all checks passed\n");
        std::fflush(stdout);
        std::_Exit(0); // the main window is not torn down
    });
    QTimer::singleShot(60000, [] {
        fail("timed out");
    });

    return qapp.exec();
}
