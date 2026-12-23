// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test runs a mirror that pauses every 1000 bytes. It resumes the first pause with
// File > Pause transfer, presses Stop at the second, and checks the lock file each time.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets
enum Step { ClickStart, NameProject, SetUrl, ConfirmStart, Resume, StopAtSecond, WaitEnd, Done };

HTTraQt *app;
int step = ClickStart;
QElapsedTimer sinceStep;
QByteArrayList requests;
qsizetype requestsAtPause = 0;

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

void serve(QTcpSocket *s)
{
    QObject::connect(s, &QTcpSocket::readyRead, s, [s] {
        const QByteArray req = s->peek(s->bytesAvailable());

        if (!req.contains("\r\n\r\n")) {
            return;
        }

        s->readAll();
        const QByteArray path = req.split(' ').value(1);
        requests << path;
        QByteArray body = "<html><body>";

        if (path == "/") {
            for (int i = 1; i <= 4; i++) {
                body += "<a href=\"p" + QByteArray::number(i) + ".html\">p</a>";
            }
        }

        body += "<!--" + QByteArray(3000, 'x') + "--></body></html>"; // each page outgrows the 1000-byte pause
        s->write("HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: "
                 + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        s->disconnectFromHost();
    });
}

bool paused(const QString &lock)
{
    return app->pauseOptAct->isChecked() && QFile::exists(lock);
}

void tick(const QString &url, const QString &base)
{
    const QString lock = base + "/pausewizard/hts-paused.lock";

    if (sinceStep.elapsed() > 60000) {
        fail("timed out");
    }

    switch (step) {
    case ClickStart:
        QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
        next();
        break;

    case NameProject:
        if (app->currentTab == NewProject) {
            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("pausewizard");
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case SetUrl:
        if (app->currentTab == Options) {
            app->currentWorkDir = base; // page 2 of a new project reloads the stored base folder
            app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(url);
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case ConfirmStart:
        if (app->currentTab == Confirm) {
            app->SetProfile("MaxWait", 1000); // -G1000
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case Resume:
        if (paused(lock)) {
            requestsAtPause = requests.size();
            QTimer::singleShot(0, app->pauseOptAct, &QAction::trigger);
            next();
        }

        break;

    case StopAtSecond:
        // A new request proves the first pause resumed, and this pause is the next one.
        if (requests.size() > requestsAtPause && paused(lock)) {
            QTimer::singleShot(0, app, &HTTraQt::onStopAll);
            next();
        }

        break;

    case WaitEnd:
        if (sinceStep.elapsed() > 10000) {
            fail("Stop left the engine paused");
        }

        if (app->currentTab == Final) {
            if (QFile::exists(lock)) {
                fail("the lock file is left behind");
            }

            next();
            qApp->exit();
        }

        break;

    default:
        break;
    }
}
}

int main(int argc, char **argv)
{
    QApplication qapp(argc, argv);

    QTcpServer server;

    if (!server.listen(QHostAddress::LocalHost)) {
        fail("cannot listen");
    }

    QObject::connect(&server, &QTcpServer::newConnection, [&server] {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            serve(s);
        }
    });
    const QString url = QString("http://127.0.0.1:%1/").arg(server.serverPort());

    const QString base = QCoreApplication::applicationDirPath() + "/pausewizard-base";
    QDir(base).removeRecursively();
    app = new HTTraQt(0, Qt::Window);
    app->show();

    sinceStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [url, base] {
        tick(url, base);
    });
    timer.start(100);

    qapp.exec();

    std::printf("pausewizard: all checks passed\n");
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
