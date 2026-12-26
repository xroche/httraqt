// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test runs a mirror that pauses after each page, then at each pause in turn: resumes with
// File > Pause transfer, sends a second pause while Pause is ticked, deletes the lock file,
// adds a URL, and presses Cancel twice, pausing again in between, which must abort the mirror.

#include <QFile>
#include <QMessageBox>
#include <QThread>
#include "wizardtest.h"
#include "htinterface.h"

using namespace wizard;

namespace
{
enum OwnStep { Resume = MirrorStarted, SecondCallback, HeldPause, DeleteLock, Resumed, AddAtPause, ConfirmAdd, AddTaken,
               WaitAdded, StopAtPause, WaitEnd, Done
             };

QByteArrayList requests;
qsizetype requestsAtPause = 0;
int heldTicks = 0;
QThread *secondCallback;
bool cancelling = false; // the tick timer also fires inside the Cancel boxes

QByteArray serve(const QByteArray &path)
{
    if (requests.isEmpty() && app->pauseOptAct->isChecked()) {
        fail("a new mirror kept Pause ticked");
    }

    requests << path;
    QByteArray body = "<html><body>";
    const int page = path.mid(2, path.indexOf('.') - 2).toInt(); // "/p7.html" is 7, any other path 0

    // A chain always leaves a next page to prove a resume with.
    if (page < 50) {
        body += "<a href=\"p" + QByteArray::number(page + 1) + ".html\">p</a>";
    }

    return body + "<!--" + QByteArray(3000, 'x') + "--></body></html>"; // each page outgrows the 1000-byte pause
}

void setup(Page page)
{
    if (page == Confirm) {
        app->SetProfile("MaxWait", 1000); // -G1000
        app->SetProfile("Sockets", 1); // one page per pause
        app->pauseOptAct->setChecked(true); // left from a previous mirror
        app->pauseHeld = true;
    }
}

QMessageBox *messageBox()
{
    return qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
}

// Presses Cancel and answers Yes, as the user does.
void cancel()
{
    QTimer yes;
    QObject::connect(&yes, &QTimer::timeout, [&yes] {
        if (QMessageBox *q = messageBox()) {
            if (q->text() != cTranslator::translate(_STOPPROG)) {
                fail("Cancel did not ask to stop the mirror");
            }

            yes.stop();
            q->button(QMessageBox::Yes)->click();
        }
    });
    yes.start(10);
    app->buttonsWidget->stopButton->click();
}

void tick(const QString &url, const QString &base)
{
    const QString lock = base + "/pausewizard/hts-paused.lock";
    const QString held = base + "/held.lock";
    const bool paused = app->pauseOptAct->isChecked() && QFile::exists(lock);

    if (cancelling) {
        return;
    }

    fillWizard(url, base, "pausewizard", setup);

    if (step > ConfirmAdd && messageBox() != nullptr) {
        fail("Add URL failed");
    }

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
            cancelling = true;
            cancel();
            app->pauseOptAct->trigger(); // the engine still waits in its pause, now held again
            cancel();
            cancelling = false;

            httrackp *opt = app->global_opt;

            if (opt == NULL || app->termine) {
                fail("the mirror ended before the second Cancel");
            }

            if (app->pauseHeld || hts_setpause(opt, -1) != 0) {
                fail("the second Cancel left the engine paused");
            }

            // 3 is the cut level in htsopt.h, and hts_is_exiting() is 1 only while the resume data is kept.
            if (!app->termine_requested || opt->state.stop != 3 || hts_is_exiting(opt) != 1
                    || wrapper_loop(NULL, opt, NULL, 0, 0, 0, 0, 0, NULL) != 0) {
                fail("the second Cancel did not abort the mirror");
            }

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

int finish(const QString &base)
{
    // As in WinHTTrack, an aborted mirror can still be continued.
    if (!QFile::exists(base + "/pausewizard/hts-cache/interrupted.lock")) {
        std::printf("FAIL: the aborted mirror left no interrupted.lock\n");
        return 1;
    }

    return 0;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "pausewizard", serve, tick, finish);
}
