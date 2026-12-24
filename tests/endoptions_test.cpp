// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The end of a mirror must close the "Change options" dialog opened during it.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QPointer>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"
#include "OptionsDialog.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets
enum Step { ClickStart, NameProject, SetUrl, ConfirmStart, OpenOptions, EndMirror, ReachEnd, CheckClosed, Done };

HTTraQt *app;
QPointer<QTcpSocket> slow;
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

const int slowSize = 100000;

// "/slow.bin" stalls after a few bytes until the test sends the rest.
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
            s->write("HTTP/1.0 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: "
                     + QByteArray::number(slowSize) + "\r\n\r\n" + QByteArray(100, 'x'));
            slow = s;
        } else {
            s->write("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n");
            s->disconnectFromHost();
        }
    });
}

OptionsDialog *openOptions()
{
    return qobject_cast<OptionsDialog *>(QApplication::activeModalWidget());
}

void tick(const QString &url, const QString &base)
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
            app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
            app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("endoptions");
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
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case OpenOptions:
        if (slow) {
            if (!app->modifyOptAct->isEnabled()) {
                fail("Change options is disabled during the mirror");
            }

            QTimer::singleShot(0, app->modifyOptAct, &QAction::trigger);
            next();
        }

        break;

    case EndMirror:
        if (openOptions() != nullptr && slow) {
            slow->write(QByteArray(slowSize - 100, 'x'));
            slow->disconnectFromHost();
            next();
        }

        break;

    case ReachEnd:
        if (app->currentTab == Final) {
            next();
        }

        break;

    case CheckClosed:
        if (sinceStep.elapsed() >= 500) {
            if (openOptions() != nullptr) {
                fail("the options dialog is still open after the end of the mirror");
            }

            if (app->findChild<OptionsDialog *>() != nullptr) {
                fail("the closed options dialog was not freed");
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
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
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

    const QString base = QCoreApplication::applicationDirPath() + "/endoptions-base";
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

    if (step != Done) {
        fail("the app quit too early");
    }

    std::printf("endoptions: all checks passed\n");
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
