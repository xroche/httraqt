// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Run with "off" (nothing saved) or "on": the menu item must load that state and save a toggle.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <QAction>
#include <QApplication>
#include <QSettings>
#include <QStandardPaths>
#include "httraqt.h"

namespace
{
[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: %s\n", why);
    std::fflush(nullptr);
    std::_Exit(1);
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    const bool savedOn = argc > 1 && std::strcmp(argv[1], "on") == 0;

    {
        QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
        s.remove("EndNotice");

        if (savedOn) {
            s.setValue("EndNotice", true);
        }
    }

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    QAction *act = app->findChild<QAction *>("endNoticeAct");

    if (act == nullptr || !act->isCheckable()) {
        fail("no checkable endNoticeAct");
    }

    if (act->text() != "Sound and notice when a mirror ends") {
        fail("the menu item shows another text, so the translator ids and texts are out of step");
    }

    if (act->isChecked() != savedOn) {
        fail(savedOn ? "the saved setting was not read" : "the notice is on by default");
    }

    act->trigger();

    if (QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt").value("EndNotice").toBool() == savedOn) {
        fail("the toggle was not saved");
    }

    std::printf("endnotice: all checks passed\n");
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
