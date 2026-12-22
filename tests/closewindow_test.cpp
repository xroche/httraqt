// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test closes the window during a mirror whose one file never ends. The first close must
// stop the mirror and wait, the second must cut the transfer, and the project must be resumable.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMessageBox>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets
enum Step { ClickStart, NameProject, SetUrl, ConfirmStart, CloseWhileStalled, AnswerYes, CloseAgain, Done };

HTTraQt *app;
bool slowServed = false;
int step = ClickStart;
QElapsedTimer sinceStep;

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

// "/slow.bin" stalls after a few bytes.
void serve(QTcpSocket *s)
{
    QObject::connect(s, &QTcpSocket::readyRead, s, [s] {
        const QByteArray req = s->peek(s->bytesAvailable());

        if (!req.contains("\r\n\r\n")) {
            return;
        }

        s->readAll();
        const QByteArray path = req.split(' ').value(1);

        if (path == "/") {
            const QByteArray body = "<html><body><a href=\"slow.bin\">slow</a></body></html>";
            s->write("HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: "
                     + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            s->disconnectFromHost();
        } else if (path == "/slow.bin") {
            s->write("HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\n"
                     "Content-Length: 1000000\r\n\r\n" + QByteArray(100, 'x'));
            slowServed = true;
        } else {
            s->write("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n");
            s->disconnectFromHost();
        }
    });
}

void tick(const QString &url)
{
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
            app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("closewindow");
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case SetUrl:
        if (app->currentTab == Options) {
            app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(url);
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case ConfirmStart:
        if (app->currentTab == Confirm) {
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case CloseWhileStalled:
        if (slowServed) {
            QTimer::singleShot(0, app, &QWidget::close);
            next();
        }

        break;

    case AnswerYes:
        if (QMessageBox *q = question()) {
            q->button(QMessageBox::Yes)->click();
            next();
        }

        break;

    case CloseAgain:
        // The stalled transfer keeps the mirror running, so the app must still be here.
        if (sinceStep.elapsed() >= 2000) {
            if (app->currentTab != Progress) {
                fail("the first close did not wait for the mirror");
            }

            QTimer::singleShot(0, app, &QWidget::close);
            next();
        }

        break;

    default:
        if (question() != nullptr) {
            fail("the second close asked again instead of cutting the transfers");
        }

        break;
    }
}
}

int main(int argc, char **argv)
{
    QApplication qapp(argc, argv);

    // The test deletes its project folder, so it must run in the home ctest gives it.
    if (!QDir::homePath().endsWith("closewindow-home")) {
        std::printf("FAIL: run through ctest, HOME is %s\n", qPrintable(QDir::homePath()));
        return 1;
    }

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

    const QString project = QDir::homePath() + "/My Web Sites/closewindow";
    QDir(project).removeRecursively();
    app = new HTTraQt(0, Qt::Window);
    app->show();

    sinceStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [url] {
        tick(url);
    });
    timer.start(100);

    qapp.exec();

#ifdef HTTRACK_VERSION_NUMBER
    const int lastStep = Done;
#else
    const int lastStep = CloseAgain; // httrack 3.52.0 ends the stalled mirror at the first Stop
#endif

    if (step < lastStep) {
        fail("the app quit too early");
    }

    const QString lock = project + "/hts-cache/interrupted.lock";

    if (!QFile::exists(lock)) {
        std::printf("FAIL: no %s\n", qPrintable(lock));
        return 1;
    }

    std::printf("closewindow: all checks passed\n");
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
