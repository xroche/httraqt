// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test raises each engine question from a crawl thread and checks it flashes the main window.

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QMessageBox>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include "httraqt.h"
#include "attention.h"
#include "htinterface.h"

namespace
{
QWidget *alerted = nullptr;
int alertMsec = -1;
int failures = 0;

void recordAlert(QWidget *window, int msec)
{
    alerted = window;
    alertMsec = msec;
}

void expect(bool ok, const char *what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    failures += ok ? 0 : 1;
}

// Runs ASK on a crawl thread, then closes the question it raises.
bool ask(HTTraQt *app, const std::function<void()> &ask)
{
    alerted = nullptr;
    alertMsec = -1;
    bool shown = false;
    // The question runs its own event loop, so only a timer reaches it.
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, [&shown] {
        if (QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            shown = true;
            d->reject();
        }
    });
    closer.start(50);
    QThread *t = QThread::create(ask);
    t->start();
    QElapsedTimer waited;
    waited.start();

    while (!t->isFinished() && waited.elapsed() < 20000) {
        QApplication::processEvents(QEventLoop::AllEvents, 50);
    }

    if (!t->wait(1000)) {
        expect(false, "the question was answered");
        std::fflush(nullptr);
        std::_Exit(1);
    }

    delete t;
    return shown && alerted == app && alertMsec == 0;
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->show();
    attentionAlert = recordAlert;

    expect(ask(app, [] {
        wrapper_query2(nullptr, nullptr, "Go on?");
    }), "a yes/no question flashes the main window until it is activated");
    expect(ask(app, [] {
        wrapper_query3(nullptr, nullptr, "www.example.com/a.html");
    }), "a link question flashes the main window until it is activated");

    std::printf("questionalert: %s\n", failures ? "FAIL" : "all checks passed");
    std::fflush(nullptr);
    std::_Exit(failures != 0); // the main window is not torn down
}
