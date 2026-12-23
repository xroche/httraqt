// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test runs a "+ questions" mirror of a page with two foreign links. It answers the
// first "Link detected" question, presses Stop at the second, and checks the engine log.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"
#include "LinkDialog.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets
enum Step { ClickStart, NameProject, SetUrl, ConfirmStart, Answer, StopAtSecond, WaitEnd, Done };

HTTraQt *app;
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

void serve(QTcpSocket *s)
{
    QObject::connect(s, &QTcpSocket::readyRead, s, [s] {
        const QByteArray req = s->peek(s->bytesAvailable());

        if (!req.contains("\r\n\r\n")) {
            return;
        }

        s->readAll();
        const QByteArray body = req.split(' ').value(1) != "/" ? QByteArray() :
            QByteArray("<html><body><a href=\"http://www.sub.example.com/x.html\">x</a>"
            "<a href=\"http://other.example.org/y.html\">y</a></body></html>");
        s->write("HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: "
                 + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        s->disconnectFromHost();
    });
}

LinkDialog *linkDialog()
{
    return qobject_cast<LinkDialog *>(QApplication::activeModalWidget());
}

QString question(LinkDialog *d)
{
    return d->findChild<QLabel *>()->text();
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
            app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("linkwizard");
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case SetUrl:
        if (app->currentTab == Options) {
            app->currentWorkDir = base; // page 2 of a new project reloads the stored base folder
            app->widgets[Options]->findChild<QComboBox *>("comboAction")->setCurrentIndex(1); // "+ questions"
            app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(url);
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case ConfirmStart:
        if (app->currentTab == Confirm) {
            app->SetProfile("Log", 1); // the answers are checked in the log
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
            next();
        }

        break;

    case Answer:
        if (LinkDialog *d = linkDialog()) {
            if (!question(d).startsWith("www.sub.example.com/x.html")) {
                fail("the first question is not the first link");
            }

            QComboBox *scope = d->findChild<QComboBox *>();
            scope->setCurrentIndex(scope->findText("sub.example.com"));
            d->findChildren<QRadioButton *>()[LinkDialog::IgnoreBelow]->click();
            QTimer::singleShot(0, d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok), &QAbstractButton::click);
            next();
        }

        break;

    case StopAtSecond:
        if (LinkDialog *d = linkDialog()) {
            if (question(d).startsWith("other.example.org/y.html")) {
                QTimer::singleShot(0, app, &HTTraQt::onStopAll);
                next();
            }
        }

        break;

    case WaitEnd:
        if (sinceStep.elapsed() > 10000) {
            fail("Stop left the question open");
        }

        if (linkDialog() == nullptr && app->currentTab == Final) {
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

    const QString base = QCoreApplication::applicationDirPath() + "/linkwizard-base";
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

    QFile log(base + "/linkwizard/hts-log.txt");

    if (!log.open(QIODevice::ReadOnly)) {
        fail("no hts-log.txt");
    }

    const QByteArray text = log.readAll();
    // 2001 ignores sub.example.com and below (scope 1); Stop answers "" (ignore the link).
    const bool ok = text.contains("answer '2001' (n=2001) for www.sub.example.com/x.html: forbidden, filters: -*.sub.example.com/*")
                    && text.contains("answer '' (n=0) for other.example.org/y.html: forbidden");

    if (!ok) {
        std::printf("FAIL: log:\n%s\n", text.constData());
        return 1;
    }

    std::printf("linkwizard: all checks passed\n");
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
