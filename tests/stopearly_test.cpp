// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A Stop pressed as the mirror starts stops it before it follows any link.
// A launch also clears the status line a previous Stop left, and other windows see the mirror until it ends.
// The options outlive the engine thread.

#include <QFileInfo>
#include <QStandardPaths>
#include "ProgressTab.h"
#include "mirrorlock.h"
#include "wizardtest.h"

using namespace wizard;

namespace
{
enum OwnStep { WaitEnd = MirrorStarted, Done };

int requests = 0;
int linksFollowed = 0;
bool stopped = false;
bool staleStatus = false;
bool markedAtStart = false;
bool hadAppData = false;
QString projectDir;
bool optionsOutliveThread = false;

// Each page links to the next one, so only a Stop ends the mirror.
QByteArray serve(const QByteArray &path)
{
    requests++;

    if (path.startsWith("/p")) {
        linksFollowed++;
    }

    return "<html><a href=\"p" + QByteArray::number(requests) + ".html\">next</a></html>";
}

void setup(Page page)
{
    if (page != Confirm) {
        return;
    }

    hadAppData = QFileInfo::exists(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    app->progressTab()->inforun->setText("Stopping...");

    // Connected after the panel's own slot, so it runs right after launch() returns.
    auto *once = new QMetaObject::Connection;
    *once = QObject::connect(app->buttonsWidget->nextButton, &QAbstractButton::clicked, app->buttonsWidget->nextButton, [once] {
        QObject::disconnect(*once);
        delete once;
        stopped = app->engine.running();
        // Runs on the engine thread as it ends. The sleep gives the GUI thread time to free the options too early.
        QObject::connect(app->engine.thread.get(), &QThread::finished, app->engine.thread.get(), [] {
            QThread::msleep(300);
            optionsOutliveThread = app->engine.opt() != nullptr;
        }, Qt::DirectConnection);
        staleStatus = !app->progressTab()->inforun->text().isEmpty();
        projectDir = app->currentProjectDir();
        markedAtStart = mirrorRunsIn(projectDir);
        app->onStopAll();
    });
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, "stopearly", setup);

    if (step == WaitEnd && app->currentTab == Final) {
        next();
        qApp->exit();
    }
}

int finish(const QString &)
{
    // The engine can request the start page and robots.txt before Stop, so count only followed links.
    if (!stopped || linksFollowed > 0) {
        std::printf("FAIL: Stop pressed at the start: %d, %d links followed\n", stopped, linksFollowed);
        return 1;
    }

    if (!optionsOutliveThread) {
        std::printf("FAIL: the options were freed before the engine thread ended\n");
        return 1;
    }

    if (staleStatus) {
        std::printf("FAIL: the last run's status line survives a launch\n");
        return 1;
    }

    if (!markedAtStart || mirrorRunsIn(projectDir)) {
        std::printf("FAIL: other windows see the mirror: at start %d, after the end %d\n", markedAtStart, mirrorRunsIn(projectDir));
        return 1;
    }

    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);

    if (QFileInfo::exists(appData + "/mirrors") || QFileInfo::exists(appData) != hadAppData) {
        std::printf("FAIL: the mirror marks folders survive the end of the mirror\n");
        return 1;
    }

    return 0;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "stopearly", serve, tick, finish);
}
