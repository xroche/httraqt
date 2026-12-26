// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Log > View file transfers opens the first transfer row's details, and only while a mirror runs.
// The mirror end closes that window and brings back a window hidden in the tray, as WinHTTrack does.

#include <cstdio>
#include <QAction>
#include <QApplication>
#include <QPointer>
#include <QStandardPaths>
#include <QMenu>
#include "httraqt.h"
#include "TransferDialog.h"

namespace
{
int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// Triggers @p act and says whether it opened a transfer window, which it then closes.
bool opensTransfer(HTTraQt &app, QAction *act)
{
    act->trigger();
    TransferDialog *d = app.findChild<TransferDialog *>();
    delete d;
    return d != nullptr;
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    QAction *act = app.findChild<QAction *>("viewTransferAct");
    QMenu *log = app.findChild<QMenu *>("menuLog");
    expect(act && log && log->actions().contains(act), "the Log menu has View file transfers");

    if (!act) {
        return 1;
    }

    expect(!act->isEnabled(), "it is disabled while no mirror runs");
    act->setEnabled(true); // as the progress page does, which this test cannot open without starting a mirror

    app.StatsBuffer[0].strStatus.clear();
    expect(!opensTransfer(app, act), "an empty first row opens nothing");

    app.StatsBuffer[1].strStatus = "receive";
    expect(!opensTransfer(app, act), "it shows the first row only");

    app.StatsBuffer[0].strStatus = "receive";
    app.StatsBuffer[0].name = "index.html";
    expect(opensTransfer(app, act), "an active first row opens its details");

    app.show();
    act->trigger();
    act->trigger();
    const QList<TransferDialog *> both = app.findChildren<TransferDialog *>();
    expect(both.size() == 2, "each click opens its own transfer window");
    QPointer<TransferDialog> open = both.value(0);
    QPointer<TransferDialog> second = both.value(1);
    app.hide(); // as the tray does, which offscreen has not
    app.currentTab = 4;
    QMetaObject::invokeMethod(&app, "threadFinished");
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    expect(open == nullptr && second == nullptr, "the mirror end closes every transfer window");
    expect(app.isVisible(), "the mirror end brings the window back from the tray");

    app.showMinimized();
    app.currentTab = 4;
    QMetaObject::invokeMethod(&app, "threadFinished");
    expect(app.isMinimized(), "the mirror end leaves a minimized window alone");

    app.activatePage(5);
    expect(!act->isEnabled(), "the end page disables it");

    if (failures == 0) {
        std::printf("transfersmenu: all checks passed\n");
    }

    return failures != 0;
}
