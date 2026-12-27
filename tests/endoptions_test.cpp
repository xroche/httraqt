// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The end of a mirror must close the "Change options" dialog opened during it, even when it was asked for twice.

#include <QAction>
#include <QPointer>
#include "wizardtest.h"
#include "OptionsDialog.h"
#include "testdir.h"

using namespace wizard;

namespace
{
enum OwnStep { OpenOptions = MirrorStarted, OpenAgain, EndMirror, ReachEnd, CheckFreed, Done };

QPointer<QTcpSocket> slow;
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

OptionsDialog *optionsBox()
{
    return qobject_cast<OptionsDialog *>(QApplication::activeModalWidget());
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, "endoptions", [](Page) {});

    switch (step) {
    case OpenOptions:
        if (slow) {
            if (!app->modifyOptAct->isEnabled()) {
                fail("Change options is disabled during the mirror");
            }

            QTimer::singleShot(0, app->modifyOptAct, &QAction::trigger);
            next();
        }

        break;

    case OpenAgain:
        if (optionsBox() != nullptr) {
            QTimer::singleShot(0, app->modifyOptAct, &QAction::trigger); // as the tray menu can
            next();
        }

        break;

    case EndMirror:
        if (app->findChildren<OptionsDialog *>().size() != 1) {
            fail("asking twice opened a second options dialog");
        }

        if (optionsBox() != nullptr && slow) {
            slow->write(QByteArray(slowSize - 100, 'x'));
            slow->disconnectFromHost();
            next();
        }

        break;

    case ReachEnd:
        if (app->currentTab == Final) {
            for (OptionsDialog *d : app->findChildren<OptionsDialog *>()) {
                if (d->isVisible()) {
                    fail("an options dialog is still open after the end of the mirror");
                }
            }

            next();
        }

        break;

    case CheckFreed:
        if (!app->findChildren<OptionsDialog *>().isEmpty()) {
            fail("the closed options dialog was not freed");
        }

        next();
        qApp->exit();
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

    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server] {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            serve(s);
        }
    });
    const QString url = QString("http://127.0.0.1:%1/").arg(server.serverPort());

    const QString base = testDir() + "/endoptions-base";
    QDir(base).removeRecursively();
    app = new HTTraQt(0, Qt::Window);
    app->show();

    sinceStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &timer, [url, base] {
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
