// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks that the yes/no, link and new-login questions flash the main window while they are open.

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <QAbstractButton>
#include <QApplication>
#include <QMessageBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include "httraqt.h"
#include "attention.h"
#include "htinterface.h"

namespace
{
HTTraQt *app;
QWidget *alerted = nullptr;
int alertMsec = -1;
bool alertOnGuiThread = false;
int failures = 0;

void recordAlert(QWidget *window, int msec)
{
    alerted = window;
    alertMsec = msec;
    alertOnGuiThread = QThread::currentThread() == qApp->thread();
}

void expect(bool ok, const char *what)
{
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    failures += ok ? 0 : 1;
}

// Runs RAISE on a crawl thread and closes the question it opens. Was it over the main window, with the alert up?
bool alertedWhileOpen(const std::function<void()> &raise)
{
    alerted = nullptr;
    alertMsec = -1;
    alertOnGuiThread = false;
    bool open = false;
    bool alertedThen = false;
    // The question runs its own event loop, so only a timer reaches it.
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &closer, [&open, &alertedThen] {
        if (QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            open = true;
            alertedThen = alerted == app && alertMsec == 0 && alertOnGuiThread && d->parentWidget() == app;
            d->reject();
        }
    });
    closer.start(50);
    QThread *t = QThread::create(raise);
    t->start();
    QElapsedTimer waited;
    waited.start();

    while (!t->isFinished() && waited.elapsed() < 20000) {
        QApplication::processEvents(QEventLoop::AllEvents, 50);
    }

    if (!t->isFinished()) {
        expect(false, "the question was answered");
        std::fflush(nullptr);
        std::_Exit(1);
    }

    t->wait();
    delete t;
    return open && alertedThen;
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    app = new HTTraQt(0, Qt::Window);
    app->show();
    attentionAlert = recordAlert;

    expect(alertedWhileOpen([] {
        wrapper_query2(nullptr, nullptr, "Go on?");
    }), "a yes/no question flashes the main window and opens over it");
    expect(alertedWhileOpen([] {
        wrapper_query3(nullptr, nullptr, "www.example.com/a.html");
    }), "a link question flashes the main window and opens over it");
    expect(alertedWhileOpen([] {
        QMetaObject::invokeMethod(app, [] {
            app->askRelogin(QUrl("https://www.example.com/login"));
        }, Qt::BlockingQueuedConnection);
    }), "a new-login question flashes the main window and opens over it");

    // The engine reads "Y" for Yes and "N" for anything else.
    for (const bool yes : {true, false}) {
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, &answer, [yes] {
            if (QMessageBox *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                b->button(yes ? QMessageBox::Yes : QMessageBox::No)->click();
            }
        });
        answer.start(50);
        QByteArray got;
        QThread *t = QThread::create([&got] {
            got = wrapper_query2(nullptr, nullptr, "Go on?");
        });
        t->start();
        QElapsedTimer waited;
        waited.start();

        while (!t->isFinished() && waited.elapsed() < 20000) {
            QApplication::processEvents(QEventLoop::AllEvents, 50);
        }

        if (!t->isFinished()) {
            expect(false, "the yes/no question was answered");
            std::fflush(nullptr);
            std::_Exit(1);
        }

        t->wait();
        delete t;
        expect(got == (yes ? "Y" : "N"), yes ? "Yes answers the engine Y" : "No answers the engine N");
    }

    std::printf("questionalert: %s\n", failures ? "FAIL" : "all checks passed");
    std::fflush(nullptr);
    std::_Exit(failures != 0); // the main window is not torn down
}
