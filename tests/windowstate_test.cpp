// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Like WinHTTrack, the first run opens maximized, and the next runs get back the size and maximized state.

#include <cstdio>
#include <cstdlib>
#include <QApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include "httraqt.h"

namespace
{
int failures = 0;

void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

/// Opens a new main window as main() does, and lets it settle.
HTTraQt *open()
{
    HTTraQt *w = new HTTraQt(0, Qt::Window);
    w->show();
    QApplication::processEvents();
    return w;
}

/// Closes the window with the title bar button, which is not the File > Exit menu.
void closeWindow(HTTraQt *w)
{
    QTimer timeout;
    QObject::connect(&timeout, &QTimer::timeout, [] {
        std::printf("FAIL: the window did not close\n");
        std::fflush(nullptr);
        std::_Exit(1);
    });
    timeout.start(10000);
    QTimer::singleShot(0, w, &QWidget::close);
    QApplication::exec();
    w->hide();
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt").clear();

    HTTraQt *w = open();
    check(w->isMaximized(), "the first run is not maximized");
    closeWindow(w);

    w = open();
    check(w->isMaximized(), "a window closed maximized does not reopen maximized");
    w->showNormal();
    w->resize(w->minimumSizeHint() + QSize(40, 30));
    QApplication::processEvents();
    const QSize size = w->size();
    closeWindow(w);

    w = open();
    check(!w->isMaximized(), "a window closed at normal size reopens maximized");
    check(w->size() == size, "a window closed at normal size does not keep its size");

    const QSize oldSize = w->minimumSizeHint() + QSize(20, 10);
    closeWindow(w);

    // Older versions saved only the position and the size.
    {
        QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
        s.remove("geometry");
        s.setValue("size", oldSize);
    }
    w = open();
    check(!w->isMaximized() && w->size() == oldSize, "the size saved by an older version is lost");

    if (failures == 0) {
        std::printf("windowstate: all checks passed\n");
    }

    std::fflush(stdout);
    std::_Exit(failures == 0 ? 0 : 1); // the main windows are not torn down
}
