// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

// Races between the engine thread and the GUI, for ThreadSanitizer (tsan_check.py). By default a mirror waits for its
// start hour, then crawls, while the language menu switches the language at every tick. "ended" ends a session
// from another thread while the progress page refreshes.

#include <atomic>
#include <thread>
#include <QActionGroup>
#include <QDirIterator>
#include <QTime>
#include "wizardtest.h"
#include "ConfirmTab.h"
#include "htinterface.h"
#include "ProgressTab.h"

using namespace wizard;

namespace
{
enum OwnStep { Racing = MirrorStarted, Done };

const int pages = 40;
int switches = 0;
bool countdownSeen = false;

QByteArray serve(const QByteArray &path)
{
    if (path != "/") {
        return "<html><body>page</body></html>";
    }

    QByteArray body = "<html><body>";

    for (int i = 0; i < pages; i++) {
        body += "<a href=\"p" + QByteArray::number(i) + ".html\">p</a>";
    }

    return body + "</body></html>";
}

void setup(Page page)
{
    if (page == Confirm) {
        const QTime start = QTime::currentTime().addSecs(3);
        ConfirmTab *confirm = static_cast<ConfirmTab *>(app->widgets[Confirm]);
        confirm->labelHH->setText(QString::number(start.hour()));
        confirm->labelMM->setText(QString::number(start.minute()));
        confirm->labelSS->setText(QString::number(qMax(start.second(), 1))); // 00:00:00 schedules nothing
    }
}

// Triggers the next entry of the language menu, as a user does.
void switchLanguage()
{
    for (QActionGroup *group : app->findChildren<QActionGroup *>()) {
        const QList<QAction *> langs = group->actions();

        if (langs.size() > 1 && !langs.first()->data().toString().isEmpty()) {
            langs[switches++ % langs.size()]->trigger();
            return;
        }
    }

    fail("no language menu with two entries");
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, "enginerace", setup);

    if (step != Racing) {
        return;
    }

    if (sinceStep.elapsed() > 60000) {
        fail("the mirror did not end");
    }

    {
        QMutexLocker lock(&app->engine.mutex);
        countdownSeen |= app->engine.info.stat_nsocket == -1;
    }

    if (app->currentTab == Final) {
        next();
        qApp->exit();
        return;
    }

    switchLanguage();
}

int finish(const QString &base)
{
    int failed = 0;

    if (!countdownSeen) {
        std::printf("FAIL: the progress page never showed the wait for the start hour\n");
        failed++;
    }

    if (switches < 20) {
        std::printf("FAIL: only %d language switches during the mirror\n", switches);
        failed++;
    }

    int saved = 0;

    for (QDirIterator it(base + "/enginerace", {"p*.html"}, QDir::Files, QDirIterator::Subdirectories); it.hasNext(); it.next()) {
        saved++;
    }

    if (saved != pages) {
        std::printf("FAIL: the crawl saved %d pages of %d\n", saved, pages);
        failed++;
    }

    return failed;
}

// The engine's end hook runs between two refreshes of the progress page. Relaxed atomics order the three steps
// without a happens-before edge, so TSan sees any unguarded access to the end flag on both sides.
int endedRace(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    app = new HTTraQt(0, Qt::Window);
    ProgressTab *progress = static_cast<ProgressTab *>(app->widgets[Progress]);
    app->engine.newOpt();
    t_hts_callbackarg carg{};
    carg.userdef = &app->engine;
    std::atomic<int> turn{0};
    std::thread engine([&carg, &turn] {
        while (turn.load(std::memory_order_relaxed) != 1) {
            std::this_thread::yield();
        }

        wrapper_end(&carg, nullptr);
        turn.store(2, std::memory_order_relaxed);
    });
    progress->update();
    turn.store(1, std::memory_order_relaxed);

    while (turn.load(std::memory_order_relaxed) != 2) {
        std::this_thread::yield();
    }

    progress->update();
    engine.join();
    const bool ended = app->engine.ended;
    app->engine.freeOpt();
    std::printf("enginerace ended: %s\n", ended ? "all checks passed" : "FAIL: the end hook did not end the session");
    std::fflush(nullptr);
    std::_Exit(ended ? 0 : 1); // the main window is not torn down
}
}

int main(int argc, char **argv)
{
    if (argc > 1 && QByteArray(argv[1]) == "ended") {
        return endedRace(argc, argv);
    }

    run(argc, argv, "enginerace", serve, tick, finish);
}
