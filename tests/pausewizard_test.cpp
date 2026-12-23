// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test runs a mirror that pauses after each page, then at each pause in turn: resumes with
// File > Pause transfer, sends a second pause while Pause is ticked, deletes the lock file,
// adds a URL, and presses Stop.

#include <QFile>
#include <QMessageBox>
#include <QThread>
#include "wizardtest.h"
#include "htinterface.h"

using namespace wizard;

namespace
{
enum OwnStep { Resume = Running, SecondCallback, HeldPause, DeleteLock, Resumed, AddAtPause, ConfirmAdd, AddTaken,
               WaitAdded, StopAtPause, WaitEnd, Done
             };

QByteArrayList requests;
qsizetype requestsAtPause = 0;
int heldTicks = 0;
QThread *secondCallback;

QByteArray serve(const QByteArray &path)
{
    requests << path;
    QByteArray body = "<html><body>";

    if (path == "/") {
        for (int i = 1; i <= 12; i++) {
            body += "<a href=\"p" + QByteArray::number(i) + ".html\">p</a>";
        }
    }

    return body + "<!--" + QByteArray(3000, 'x') + "--></body></html>"; // each page outgrows the 1000-byte pause
}

void setup(Page page)
{
    if (page == Confirm) {
        app->SetProfile("MaxWait", 1000); // -G1000
        app->SetProfile("Sockets", 1); // one page per pause
    }
}

QMessageBox *messageBox()
{
    return qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
}

void tick(const QString &url, const QString &base)
{
    const QString lock = base + "/pausewizard/hts-paused.lock";
    const QString held = base + "/held.lock";
    const bool paused = app->pauseOptAct->isChecked() && QFile::exists(lock);

    startTick(url, base, "pausewizard", setup);

    switch (step) {
    case Resume:
        if (paused) {
            app->pauseOptAct->trigger();
            next();
        }

        break;

    // The engine never pauses while Pause holds its requests, so a second call stands in for that race.
    case SecondCallback:
        if (paused) {
            QFile f(held);

            if (!f.open(QIODevice::WriteOnly)) {
                fail("cannot write the second lock");
            }

            secondCallback = QThread::create([held] {
                wrapper_pause(nullptr, nullptr, held.toUtf8().constData());
            });
            secondCallback->start();
            next();
        }

        break;

    case HeldPause:
        if (!app->pauseOptAct->isChecked() || !QFile::exists(held)) {
            fail("a pause callback unticked a user pause");
        }

        if (++heldTicks == 10) {
            app->pauseOptAct->trigger();
            next();
        }

        break;

    case DeleteLock:
        if (paused && secondCallback->isFinished()) {
            if (QFile::exists(held)) {
                fail("the second lock is left behind");
            }

            requestsAtPause = requests.size();
            QFile::remove(lock);
            next();
        }

        break;

    case Resumed:
        // Pause ticked would hold every new request.
        if (requests.size() > requestsAtPause) {
            next();
        }

        break;

    case AddAtPause:
        if (paused) {
            requestsAtPause = requests.size();
            QTimer::singleShot(0, app, [url] {
                app->addDroppedUrls({url + "added.html"});
            });
            next();
        }

        break;

    case ConfirmAdd:
        if (QMessageBox *q = messageBox()) {
            QTimer::singleShot(0, q->button(QMessageBox::Yes), &QAbstractButton::click);
            next();
        }

        break;

    case AddTaken:
        if (messageBox() != nullptr) {
            fail("Add URL failed");
        }

        // Pause is still ticked, so a new request too proves the add released the engine.
        if (!QFile::exists(lock) || requests.size() > requestsAtPause) {
            app->pauseOptAct->trigger();
            next();
        }

        break;

    case WaitAdded:
        if (paused) {
            app->pauseOptAct->trigger();
        }

        if (requests.contains("/added.html")) {
            next();
        }

        break;

    case StopAtPause:
        if (paused) {
            QTimer::singleShot(0, app, &HTTraQt::onStopAll);
            next();
        }

        break;

    case WaitEnd:
        if (sinceStep.elapsed() > 10000) {
            fail("Stop left the engine paused");
        }

        if (app->currentTab == Final) {
            next();
            qApp->exit();
        }

        break;

    default:
        break;
    }
}

int finish(const QString &)
{
    return 0;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "pausewizard", serve, tick, finish);
}
