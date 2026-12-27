// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// "Reset to default options" must save the built-in defaults on Yes, as WinHTTrack does, and nothing on No.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QMessageBox>
#include <QSettings>
#include <QTimer>
#include <QStandardPaths>
#include "httraqt.h"
#include "usersettings.h"

namespace
{
QMessageBox::StandardButton answer = QMessageBox::No;

[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: %s\n", why);
    std::fflush(nullptr);
    std::_Exit(1);
}

int openDepth(HTTraQt *app)
{
    int depth = 0;
    app->GetProfile("Depth", depth);
    return depth;
}

void reset(HTTraQt *app, QMessageBox::StandardButton button)
{
    answer = button;

    if (!QMetaObject::invokeMethod(app, "resetToDefault")) {
        fail("no resetToDefault slot");
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);

    {
        QSettings s = userSettings();
        s.setValue("Depth", "7");
        s.setValue("WorkDir", "/saved/base");
    }

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->show();

    if (openDepth(app) != 7) {
        fail("the saved defaults were not loaded");
    }

    QTimer clicker;
    QObject::connect(&clicker, &QTimer::timeout, &clicker, [] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            box->button(answer)->click();
        }
    });
    clicker.start(100);

    QTimer::singleShot(0, app, [app] {
        QSettings s = userSettings();

        app->SetProfile("Depth", 5); // the user edits one project's options
        reset(app, QMessageBox::No);

        if (openDepth(app) != 5 || s.value("Depth").toString() != "7") {
            fail("No changed the options");
        }

        app->currentWorkDir = "/opened/project/base"; // as File > Open sets it
        reset(app, QMessageBox::Yes);

        if (openDepth(app) != -1) {
            fail("the open options were not reset");
        }

        if (!s.contains("Depth") || !s.value("Depth").toString().isEmpty()) {
            fail("the reset was not saved as the new defaults");
        }

        if (s.value("WorkDir").toString() != "/saved/base") {
            fail("the reset saved the base folder");
        }

        std::printf("resetdefaults: all checks passed\n");
        std::fflush(stdout);
        std::_Exit(0); // the main window is not torn down
    });
    QTimer::singleShot(60000, &qapp, [] {
        fail("timed out");
    });

    return qapp.exec();
}
