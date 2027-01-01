// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test runs a mirror that pauses after each page, then at each pause in turn: resumes with
// File > Pause transfer, sends a second pause while Pause is ticked, deletes the lock file,
// adds a URL, then presses Stop twice while the engine parses a page, pausing in between.
// The second press must cut the parse, and a new mirror must then run.

#include <atomic>
#include <cstring>
#include <QDirIterator>
#include <QFile>
#include <QMessageBox>
#include <QThread>
#include "wizardtest.h"
#include "htinterface.h"

using namespace wizard;

namespace
{
enum OwnStep { Resume = MirrorStarted, SecondCallback, HeldPause, DeleteLock, Resumed, AddAtPause, ConfirmAdd, AddTaken,
               WaitAdded, HoldParse, StopTwice, WaitEnd, Relaunched, Done
             };

QByteArrayList requests;
qsizetype requestsAtPause = 0;
int heldTicks = 0;
QThread *secondCallback;
bool cancelling = false; // the tick timer also fires inside the Stop boxes, and would run a step twice

// The user's cut level in htsopt.h, which a second stop sets.
constexpr int cutStop = 3;
const QByteArray bigEnd = "<!--big page end-->";
bool bigNext = false;
std::atomic<bool> parseHeld{false};
std::atomic<bool> parseReleased{false};

// Holds the engine inside the big page's parse until both Stops are pressed.
int holdParse(t_hts_callbackarg *, httrackp *opt, char *link)
{
    if (std::strncmp(link, "big", 3) == 0 && !parseReleased) {
        parseHeld = true;

        while (!parseReleased) {
            QThread::msleep(10);
        }

        hts_is_parsing(opt, 0); // the parse calls the loop hook at its next pass
    }

    return 1;
}

QByteArray serve(const QByteArray &path)
{
    if (requests.isEmpty() && app->pauseOptAct->isChecked()) {
        fail("a new mirror kept Pause ticked");
    }

    requests << path;

    if (bigNext) {
        bigNext = false;
        QByteArray big = "<html><body>";

        for (int i = 0; i < 1000; i++) {
            big += "<a href=\"big" + QByteArray::number(i) + ".html\">b</a>";
        }

        return big + bigEnd + "</body></html>";
    }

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
        app->engine.pauseHeld = true;
    }
}

QMessageBox *messageBox()
{
    return qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
}

// Presses Stop and answers Yes, as the user does.
void cancel()
{
    bool asked = false;
    QTimer yes;
    QObject::connect(&yes, &QTimer::timeout, &yes, [&yes, &asked] {
        if (QMessageBox *q = messageBox()) {
            if (q->text() != cTranslator::translate(_STOP_MIRROR)) {
                fail("Stop did not ask to stop the mirror");
            }

#ifdef Q_OS_WIN
            const QString stop = cTranslator::translate(_YES), keep = cTranslator::translate(_NO);
#else
            const QString stop = cTranslator::translate(_STOP_VERB), keep = cTranslator::translate(_CONTINUE);
#endif

            const QStringList shown{q->windowTitle(), q->button(QMessageBox::Yes)->text().remove('&'),
                                    q->button(QMessageBox::No)->text().remove('&')};
#ifdef Q_OS_MACOS
            const QString title; // macOS shows no title
#else
            const QString title = PROGRAM_NAME;
#endif

            if (shown != QStringList{title, stop, keep}) {
                fail(qPrintable("the stop question has the program name as title, and Stop and Continue outside Windows: " + shown.join(" | ")));
            }

            yes.stop();
            asked = true;
            q->button(QMessageBox::Yes)->click();
        }
    });
    yes.start(10);
    app->buttonsWidget->stopButton->click();

    if (!asked) {
        fail("Stop did not ask to stop the mirror");
    }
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
                t_hts_callbackarg carg{};
                carg.userdef = &app->engine;
                wrapper_pause(&carg, nullptr, held.toUtf8().constData());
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

    case HoldParse:
        if (paused) {
            CHAIN_FUNCTION(app->engine.opt(), linkdetected, holdParse, NULL); // safe while the engine waits in its pause
            bigNext = true;
            app->pauseOptAct->trigger();
            next();
        }

        break;

    case StopTwice:
        if (paused) {
            app->pauseOptAct->trigger(); // the big page comes after the next pause
        }

        if (parseHeld) {
            cancelling = true;
            cancel();
            app->pauseOptAct->trigger(); // held again, so the second Stop must release it

            if (app->engine.opt() == NULL || app->engine.ended) {
                fail("the mirror ended before the second Stop");
            }

            cancel();
            cancelling = false;
            httrackp *opt = app->engine.opt();

            if (app->engine.pauseHeld || hts_setpause(opt, -1) != 0) {
                fail("the second Stop left the engine paused");
            }

            // hts_is_exiting() is 1 only while the resume data is kept.
            if (!app->engine.abortRequested || opt->state.stop != cutStop || hts_is_exiting(opt) != 1) {
                fail("the second Stop did not abort the mirror");
            }

            parseReleased = true;
            next();
        }

        break;

    case WaitEnd:
        // The end takes well under a second here, so 30 s leaves room for a sanitizer build on a busy runner.
        if (sinceStep.elapsed() > 30000) {
            fail("the second Stop did not end the mirror");
        }

        if (app->currentTab == Final) {
            // As in WinHTTrack, an aborted mirror can still be continued.
            if (!QFile::exists(base + "/pausewizard/hts-cache/interrupted.lock")) {
                fail("the aborted mirror left no interrupted.lock");
            }

            for (QDirIterator it(base + "/pausewizard", {"*.html"}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
                QFile f(it.next());

                if (f.open(QIODevice::ReadOnly) && f.readAll().contains(bigEnd)) {
                    fail("the second Stop let the engine parse the whole page");
                }
            }

            requestsAtPause = requests.size();
            app->activatePage(4); // starts the mirror again, as the Progress page does

            if (app->engine.abortRequested) {
                fail("a new mirror kept the abort of the last one");
            }

            next();
        }

        break;

    // An abort left set would end the new mirror before its first request.
    case Relaunched:
        if (requests.size() > requestsAtPause) {
            next();
            qApp->exit();
        } else if (app->currentTab == Final) {
            fail("a new mirror ended before its first request");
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
