// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// During a mirror the progress page refreshes every 100 ms, as WinHTTrack does,
// and a refresh that changes nothing repaints nothing.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"
#include "ProgressTab.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm, Progress, Final }; // order of HTTraQt::widgets

int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

class PaintCounter : public QObject
{
public:
    int paints = 0;

protected:
    bool eventFilter(QObject *, QEvent *e) override
    {
        if (e->type() == QEvent::Paint) {
            paints++;
        }

        return false;
    }
};

// Waits in the event loop for @p ms milliseconds.
void wait(int ms)
{
    QElapsedTimer t;
    t.start();

    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;
    HTTraQt app(0, Qt::Window);
    app.show();
    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[Progress]);

    // The server holds the request until the checks are done, then answers 404 so the mirror ends.
    bool release = false;
    QList<QTcpSocket *> held;
    QTcpServer server;
    expect(server.listen(QHostAddress::LocalHost), "the test server listens");
    QObject::connect(&server, &QTcpServer::newConnection, [&server, &held] {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            held.append(s);
        }
    });
    auto answer = [&held] {
        for (QTcpSocket *s : held) {
            s->readAll();
            s->write("HTTP/1.0 404 Not Found\r\nContent-Length: 0\r\n\r\n");
            s->disconnectFromHost();
        }

        held.clear();
    };

    int ticks = 0;
    QObject::connect(app.timerProgressUpdate, &QTimer::timeout, [&ticks] { ticks++; });

    int step = 0;
    QElapsedTimer elapsed;
    elapsed.start();
    QTimer driver;
    QObject::connect(&driver, &QTimer::timeout, [&] {
        if (elapsed.elapsed() > 60000) {
            std::printf("FAIL: the mirror did not reach the end page (step %d)\n", step);
            std::_Exit(1);
        }

        if (release) {
            answer();
        }

        if (step == 0) {
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 1 && app.currentTab == NewProject) {
            app.widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(tmp.path());
            app.widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("progresstimer");
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 2 && app.currentTab == Options) {
            app.currentWorkDir = tmp.path();
            app.widgets[Options]->findChild<QTextEdit *>("textEdit")->setText(
                QString("http://127.0.0.1:%1/").arg(server.serverPort()));
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 3 && app.currentTab == Confirm) {
            QTimer::singleShot(0, app.buttonsWidget->nextButton, &QAbstractButton::click);
            step++;
        } else if (step == 4 && app.currentTab == Progress && !held.isEmpty()) {
            step++;
            driver.stop();

            ticks = 0;
            wait(1000);
            expect(ticks >= 5, "the progress page refreshes several times a second");
            expect(ticks <= 15, "the progress page refreshes no faster than every 100 ms");

            // A refresh with the same statistics must not repaint the page.
            app.timerProgressUpdate->stop();
            wait(100);
            PaintCounter counter;
            const QList<QWidget *> children = progress->findChildren<QWidget *>();

            for (QWidget *w : children) {
                w->installEventFilter(&counter);
            }

            app.mutex.lock();
            progress->inProcessRefresh();
            app.mutex.unlock();
            wait(100);
            expect(counter.paints == 0, "a refresh that changes nothing repaints nothing");

            for (QWidget *w : children) {
                w->removeEventFilter(&counter);
            }

            app.timerProgressUpdate->start();
            release = true;
            driver.start(50);
        } else if (step == 5 && app.currentTab == Final) {
            qApp->exit();
        }
    });
    driver.start(50);
    qApp->exec();

    expect(step == 5, "the test reached the progress page with a request in flight");

    if (failures == 0) {
        std::printf("progresstimer: all checks passed\n");
    }

    return failures != 0;
}
