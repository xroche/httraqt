// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test runs a "+ questions" mirror of a page with two foreign links, answers each
// "Link detected" question, and checks the engine log records both answers.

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
enum Step { ClickStart, NameProject, SetUrl, ConfirmStart, Answer, Done };

HTTraQt *app;
int step = ClickStart;
int answered = 0;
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
            "<html><body><a href=\"http://www.sub.example.com/x.html\">x</a>"
            "<a href=\"http://other.example.org/y.html\">y</a></body></html>";
        s->write("HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: "
                 + QByteArray::number(body.size()) + "\r\n\r\n" + body);
        s->disconnectFromHost();
    });
}

// Ignores sub.example.com and below for the first link, and the domain of the second.
void answer(LinkDialog *d)
{
    QString question;

    for (QLabel *l : d->findChildren<QLabel *>()) {
        question += l->text();
    }

    const QList<QRadioButton *> rows = d->findChildren<QRadioButton *>();

    if (question.startsWith("www.sub.example.com/x.html")) {
        QComboBox *scope = d->findChild<QComboBox *>();
        scope->setCurrentIndex(scope->findText("sub.example.com"));
        rows[LinkDialog::IgnoreBelow]->click();
    } else if (question.startsWith("other.example.org/y.html")) {
        rows[LinkDialog::IgnoreDomain]->click();
    } else {
        fail("unexpected question");
    }

    d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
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
        if (LinkDialog *d = qobject_cast<LinkDialog *>(QApplication::activeModalWidget())) {
            answered++;
            QTimer::singleShot(0, d, [d] {
                answer(d);
            });
            sinceStep.restart();
        } else if (app->currentTab == Final) {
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
    // Each answer is logged with the filter it added.
    const bool ok = answered == 2 && text.contains("answer '2001'") && text.contains("*.sub.example.com")
                    && text.contains("answer '2'") && text.contains("other.example.org");

    if (!ok) {
        std::printf("FAIL: %d questions answered, log:\n%s\n", answered, text.constData());
        return 1;
    }

    std::printf("linkwizard: all checks passed\n");
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
