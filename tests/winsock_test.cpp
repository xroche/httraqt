// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A mirror started from the wizard can open a socket. The test opens no Qt socket, so only the GUI can start Winsock.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets

int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// Runs a mirror of @p url through the wizard until the end page shows.
void mirror(HTTraQt &app, const QString &base, const QString &url)
{
    int step = 0;
    QElapsedTimer elapsed;
    elapsed.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&] {
        if (elapsed.elapsed() > 60000) {
            std::printf("FAIL: the mirror did not reach the end page (step %d)\n", step);
            std::_Exit(1);
        }

        if (step == 0) {
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 1 && app.currentTab == NewProject) {
            app.widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            app.widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("winsock");
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 2 && app.currentTab == Options) {
            app.currentWorkDir = base;
            app.widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(url);
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 3 && app.currentTab == Confirm) {
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 4 && app.currentTab == Final) {
            qApp->exit();
        }
    });
    timer.start(50);
    qApp->exec();
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;

    HTTraQt app(0, Qt::Window);
    app.show();
    mirror(app, tmp.path(), "http://127.0.0.1:1/"); // nothing listens on port 1

    QFile log(tmp.path() + "/winsock/hts-log.txt");
    expect(log.open(QIODevice::ReadOnly), "the mirror wrote no log");
    const QByteArray text = log.readAll();
    expect(text.contains("127.0.0.1:1"), "the log does not name the refused port");
    expect(!text.contains("Unable to create a socket"), "the engine could not create a socket");

    if (failures == 0) {
        std::printf("winsock: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
