// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// "Reset to default options" must also save the built-in defaults, as WinHTTrack does.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QMessageBox>
#include <QSettings>
#include <QTimer>
#include "httraqt.h"

namespace
{
[[noreturn]] void finish(bool ok, const char *what)
{
    std::printf("%s: %s\n", ok ? "resetdefaults" : "FAIL", what);
    std::fflush(nullptr);
    std::_Exit(ok ? 0 : 1); // the main window is not torn down
}

QString savedDepth()
{
    QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
    s.sync();
    return s.value("Depth").toString();
}
}

int main(int argc, char **argv)
{
    QApplication qapp(argc, argv);

    {
        QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
        s.clear();
        s.setValue("Depth", "7");
    }

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->show();

    int depth = 0;
    app->GetProfile("Depth", depth);

    if (depth != 7) {
        finish(false, "the saved defaults were not loaded");
    }

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());

        if (box) {
            box->button(QMessageBox::Yes)->click();
        }
    });
    answer.start(100);

    QTimer::singleShot(0, app, [app] {
        QMetaObject::invokeMethod(app, "resetToDefault");
        int depth = 0;
        app->GetProfile("Depth", depth);

        if (depth != -1) {
            finish(false, "the open options were not reset");
        }

        if (savedDepth() == "7") {
            finish(false, "the reset was not saved as the new defaults");
        }

        finish(true, "all checks passed");
    });
    QTimer::singleShot(20000, [] {
        finish(false, "timeout");
    });

    return qapp.exec();
}
