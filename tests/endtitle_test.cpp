// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// As in WinHTTrack, the end page's title says how the mirror ended, and leaving the page shows the project again.

#include <QActionGroup>
#include <QFile>
#include <QSettings>
#include <QStatusBar>
#include <QTemporaryDir>
#include "usersettings.h"
#include "wizardtest.h"

using namespace wizard;

namespace
{
enum Step { StopMirror = MirrorStarted, StoppedEnd, BackToStart, CompleteEnd, Done };

int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s (title \"%s\")\n", what, qPrintable(app->windowTitle()));
        failures++;
    }
}

void pick(const QString &language)
{
    for (QActionGroup *group : app->findChildren<QActionGroup *>()) {
        for (QAction *a : group->actions()) {
            if (a->data().toString() == language) {
                a->trigger();
                return;
            }
        }
    }

    expect(false, "the language menu has Francais");
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;
    userSettings().setValue("LANGUAGE", "English");
    app = new HTTraQt(0, Qt::Window);
    app->showProjectTitle(); // as main.cpp does
    app->show();
    expect(app->windowTitle() == "HTTraQt Website Copier - [New project]", "before a project is chosen, the title says so");
    pick("Francais");
    expect(app->windowTitle() == "HTTraQt Website Copier - [Nouveau projet]", "a language switch translates the start title");
    pick("English");

    // The first mirror's second page is held so that it can be stopped midway; the second mirror completes.
    bool hold = true;
    QList<QTcpSocket *> held;
    QTcpServer server;
    expect(server.listen(QHostAddress::LocalHost), "the test server listens");
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server, &held, &hold] {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            QObject::connect(s, &QTcpSocket::readyRead, s, [s, &held, &hold] {
                const QByteArray req = s->peek(s->bytesAvailable());

                if (!req.contains("\r\n\r\n") || held.contains(s)) {
                    return;
                }

                // Only a.html, because a stop while robots.txt is held comes before anything is downloaded.
                if (hold && req.split(' ').value(1) == "/a.html") {
                    held.append(s);
                    return;
                }

                s->readAll();
                const QByteArray body = "<html><a href=\"a.html\">a</a></html>";
                s->write("HTTP/1.0 200 OK\r\nContent-Type: text/html\r\nContent-Length: "
                         + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                s->disconnectFromHost();
            });
        }
    });

    const QString url = QString("http://127.0.0.1:%1/").arg(server.serverPort());
    const char *project = "endtitle";
    sinceStep.start();
    QTimer driver;
    QObject::connect(&driver, &QTimer::timeout, &driver, [&] {
        fillWizard(url, tmp.path(), project, [](Page page) {
            if (page == Options) {
                expect(app->currentProject.startsWith("endtitle")
                       && app->windowTitle() == QString(PROGRAM_TITLE) + " - [" + app->currentProject + ".whtt]",
                       "the wizard names the chosen project in the title");
            }
        });

        if (step == StopMirror && hold && app->currentTab == Progress && !held.isEmpty()) {
            QTimer::singleShot(0, app, &HTTraQt::onStopAll);
            next();
        } else if (step == StoppedEnd && app->currentTab != Final) {
            // A soft stop waits for the transfer in flight.
            for (QTcpSocket *s : std::as_const(held)) {
                s->write("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n");
                s->disconnectFromHost();
            }

            held.clear();
        } else if (step == StoppedEnd) {
            expect(app->windowTitle() == "Mirroring operation stopped before the end. - [endtitle.whtt]",
                   "a stopped mirror's title is the first line of its end text");
            expect(app->statusBar()->currentMessage() == "Ready", "a stopped mirror sets the status bar back to Ready");
            clickNext();
        } else if (step == BackToStart && app->currentTab == Start) {
            expect(app->windowTitle() == "HTTraQt Website Copier - [New project]", "the start page drops the project, as WinHTTrack does");
            expect(QFile::exists(tmp.path() + "/endtitle.whtt"), "Start saves the project file");
            hold = false;
            project = "endtitle2"; // a new project, so the wizard does not offer to continue the stopped one
            step = ClickStart;
            sinceStep.restart();
        } else if (step == MirrorStarted && !hold) {
            step = CompleteEnd;
        } else if (step == CompleteEnd && app->currentTab == Final) {
            expect(app->windowTitle() == "Site mirroring finished! - [endtitle2.whtt]", "a complete mirror's title says it finished");
            pick("Francais");
            expect(app->windowTitle() == QString::fromUtf8("Copie du site terminée! - [endtitle2.whtt]"), "a language switch translates the title");
            app->restartWizard();
            expect(app->windowTitle() == QString(PROGRAM_TITLE) + " - [" + app->translate(_NEWPROJECT) + "]",
                   "a new wizard has no project in its title");
            app->showTitle("x"); // as a progress title left on a page that Cancel restarts from
            app->restartWizard();
            expect(app->windowTitle() == QString(PROGRAM_TITLE) + " - [" + app->translate(_NEWPROJECT) + "]",
                   "Cancel restarts the title too");
            next();
            qApp->exit();
        } else if (sinceStep.elapsed() > 60000) {
            fail("timed out");
        }
    });
    driver.start(50);
    qApp->exec();

    expect(step == Done, "the test saw both mirrors end");

    if (failures == 0) {
        std::printf("endtitle: all checks passed\n");
    }

    std::fflush(nullptr);
    std::_Exit(failures != 0); // the main window is not torn down
}
