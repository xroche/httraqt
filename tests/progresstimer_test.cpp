// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// During a mirror the progress page refreshes every 100 ms, as WinHTTrack does,
// and a refresh that changes nothing repaints nothing.

#include <QTemporaryDir>
#include "wizardtest.h"
#include "ProgressTab.h"
#include "check.h"

using namespace wizard;

namespace
{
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

void wait(int ms)
{
    QElapsedTimer t;
    t.start();

    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
}

// Returns the paints @p counter sees until 100 ms pass without one, because a slow machine paints late.
int paintsUntilQuiet(PaintCounter &counter)
{
    QElapsedTimer cap;
    cap.start();
    int total = 0;

    do {
        counter.paints = 0;
        wait(100);
        total += counter.paints;
    } while (counter.paints != 0 && cap.elapsed() < 10000);

    return total;
}

// Counts the paints of a refresh with unchanged statistics while @p progress shows @p tab.
int paintsOfIdleRefresh(ProgressTab *progress, QWidget *tab)
{
    PaintCounter counter;
    const QList<QWidget *> children = progress->findChildren<QWidget *>();

    for (QWidget *w : children) {
        w->installEventFilter(&counter);
    }

    progress->tabWidget->setCurrentWidget(tab);
    paintsUntilQuiet(counter);

    app->engine.mutex.lock();
    progress->inProcessRefresh();
    app->engine.mutex.unlock();
    const int paints = paintsUntilQuiet(counter);

    for (QWidget *w : children) {
        w->removeEventFilter(&counter);
    }

    return paints;
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;
    app = new HTTraQt(0, Qt::Window);
    app->show();
    ProgressTab *progress = static_cast<ProgressTab *>(app->widgets[Progress]);

    // The server holds the request until the checks are done, then answers 404 so the mirror ends.
    bool release = false;
    QList<QTcpSocket *> held;
    QTcpServer server;
    expect(server.listen(QHostAddress::LocalHost), "the test server listens");
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server, &held] {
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
    QObject::connect(app->timerProgressUpdate, &QTimer::timeout, app->timerProgressUpdate, [&ticks] { ticks++; });

    const QString url = QString("http://127.0.0.1:%1/").arg(server.serverPort());
    sinceStep.start();
    QTimer driver;
    QObject::connect(&driver, &QTimer::timeout, &driver, [&] {
        fillWizard(url, tmp.path(), "progresstimer", [](Page) {});

        if (release) {
            answer();
        }

        if (step == MirrorStarted && app->currentTab == Progress && !held.isEmpty()) {
            next();
            driver.stop();

            ticks = 0;
            wait(2000);
            expect(ticks >= 8, "the progress page refreshes several times a second");
            expect(ticks <= 25, "the progress page refreshes no faster than every 100 ms");

            app->timerProgressUpdate->stop();

            for (int i = 0; i < progress->tabWidget->count(); i++) {
                if (paintsOfIdleRefresh(progress, progress->tabWidget->widget(i)) != 0) {
                    std::printf("FAIL: an idle refresh repaints the \"%s\" tab\n",
                                qPrintable(progress->tabWidget->tabText(i)));
                    failures++;
                }
            }

            app->timerProgressUpdate->start();
            release = true;
            driver.start(50);
        } else if (step > MirrorStarted && app->currentTab == Final) {
            qApp->exit();
        }
    });
    driver.start(50);
    qApp->exec();

    expect(step > MirrorStarted, "the test reached the progress page with a request in flight");

    if (failures == 0) {
        std::printf("progresstimer: all checks passed\n");
    }

    std::fflush(nullptr);
    std::_Exit(exitCode()); // the main window is not torn down
}
