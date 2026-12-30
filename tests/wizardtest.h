// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Drives the main window through the new-project wizard against a local server.

#ifndef WIZARDTEST_H
#define WIZARDTEST_H

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QStandardPaths>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QMessageBox>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"
#include "menuitems.h"
#include "testdir.h"

namespace wizard
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets
enum Step { ClickStart, NameProject, SetUrl, ConfirmStart, MirrorStarted }; // a test's own steps start at MirrorStarted

inline HTTraQt *app;
inline int step = ClickStart;
inline QElapsedTimer sinceStep;

[[noreturn]] inline void fail(const char *why)
{
    std::printf("FAIL: step %d: %s\n", step, why);
    std::fflush(nullptr);
    std::_Exit(1);
}

inline void next()
{
    step++;
    sinceStep.restart();
}

inline void clickNext()
{
    QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
    next();
}

inline bool discardAsked = false;
inline bool discardAnswered = false;
inline QTimer *discardAnswer = nullptr;

/// Presses Cancel and gives @p answer to the discard question. discardAsked then says whether it came.
inline void cancelAndAnswer(QMessageBox::StandardButton answer)
{
    discardAsked = discardAnswered = false;
    delete discardAnswer; // a stale timer would answer a later box
    QTimer::singleShot(0, app->buttonsWidget->stopButton, &QAbstractButton::click);
    discardAnswer = new QTimer(app);
    QObject::connect(discardAnswer, &QTimer::timeout, discardAnswer, [answer, tries = 0]() mutable {
        if (QMessageBox *q = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            discardAsked = q->text() == cTranslator::translate(_DISCARD_CHANGES);
            q->button(answer)->click();
        } else if (++tries < 300) {
            return;
        }

        discardAnswered = true;
        discardAnswer->stop();
    });
    discardAnswer->start(10);
}

/// Presses Cancel on changed input and answers Discard.
inline void cancelAndDiscard()
{
    cancelAndAnswer(QMessageBox::Yes);
}

/// Runs the wizard steps up to MirrorStarted; @p setup tunes the Options and Confirm pages before they are left.
inline void fillWizard(const QString &url, const QString &base, const char *project, void (*setup)(Page))
{
    if (sinceStep.elapsed() > 60000) {
        fail("timed out");
    }

    if (step == ClickStart) {
        clickNext();
    } else if (step == NameProject && app->currentTab == NewProject) {
        app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
        app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText(project);
        clickNext();
    } else if (step == SetUrl && app->currentTab == Options) {
        app->currentWorkDir = base; // page 2 of a new project reloads the stored base folder
        app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(url);
        setup(Options);
        clickNext();
    } else if (step == ConfirmStart && app->currentTab == Confirm) {
        setup(Confirm);
        clickNext();
        // Queued before the mirror can end, so it sees the progress page the click opened.
        QTimer::singleShot(0, app, [] {
            if (app->currentTab == Progress && !wrongMenuItems(app, Progress).isEmpty()) {
                fail(qPrintable("the progress page sets these items wrong:" + wrongMenuItems(app, Progress)));
            }
        });
    }
}

/// Answers each request with the HTML page @p serve returns for its path, calls @p tick every 100 ms
/// until it exits the event loop, then exits with what @p finish returns for the base folder.
[[noreturn]] inline void run(int argc, char **argv, const char *project, QByteArray (*serve)(const QByteArray &path),
                             void (*tick)(const QString &url, const QString &base), int (*finish)(const QString &base))
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTcpServer server;

    if (!server.listen(QHostAddress::LocalHost)) {
        fail("cannot listen");
    }

    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server, serve] {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            QObject::connect(s, &QTcpSocket::readyRead, s, [s, serve] {
                const QByteArray req = s->peek(s->bytesAvailable());

                if (!req.contains("\r\n\r\n")) {
                    return;
                }

                s->readAll();
                const QByteArray body = serve(req.split(' ').value(1));
                s->write("HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: "
                         + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                s->disconnectFromHost();
            });
        }
    });
    const QString url = QString("http://127.0.0.1:%1/").arg(server.serverPort());
    const QString base = testDir() + "/" + project + "-base";
    QDir(base).removeRecursively();
    app = new HTTraQt(0, Qt::Window);
    app->show();

    sinceStep.start();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &timer, [url, base, tick] {
        tick(url, base);
    });
    timer.start(100);
    qapp.exec();

    const int failed = finish(base);
    std::printf("%s: %s\n", project, failed ? "FAIL" : "all checks passed");
    std::fflush(nullptr);
    std::_Exit(failed); // the main window is not torn down
}
}

#endif
