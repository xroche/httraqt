// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Like WinHTTrack, the first run opens maximized, and the next runs get back the size and maximized state.

#include <cstdio>
#include <cstdlib>
#include <QApplication>
#include <QAction>
#include <QDataStream>
#include <QMenu>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QWindow>
#include "StartTab.h"
#include "attention.h"
#include "fitscreen.h"
#include "httraqt.h"
#include "usersettings.h"

namespace
{
int failures = 0;
int alerts = 0;

void countAlert(QWidget *, int)
{
    alerts++;
}

// Records whether a window asked to be shown without the focus.
class ShowWatcher : public QObject
{
public:
    explicit ShowWatcher(bool &seen) : quiet(seen) {}

    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Show) {
            quiet = o->property("_q_showWithoutActivating").toBool();
        }

        return false;
    }

private:
    bool &quiet;
};

void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

QSettings *settings()
{
    static QSettings s = userSettings();
    s.sync();
    return &s;
}

/// Opens a new main window and lets it settle.
HTTraQt *open()
{
    HTTraQt *w = new HTTraQt(0, Qt::Window);
    w->show();
    QApplication::processEvents();
    return w;
}

/// Un-maximizes the window and returns its size.
QSize unmaximizedSize(HTTraQt *w)
{
    w->showNormal();
    QApplication::processEvents();
    return w->size();
}

/// Closes the window as the title bar button does.
void closeWindow(HTTraQt *w)
{
    QTimer timeout;
    QObject::connect(&timeout, &QTimer::timeout, &timeout, [] {
        std::printf("FAIL: the window did not close\n");
        std::fflush(nullptr);
        std::_Exit(1);
    });
    timeout.start(10000);
    QTimer::singleShot(0, w, &QWidget::close);
    QApplication::exec();
}

/// Returns @p blob as saved on a screen twice as wide, which Qt refuses to restore.
QByteArray otherScreen(QByteArray blob)
{
    const int widthAt = 4 + 2 + 2 + 16 + 16 + 4 + 1 + 1; // magic, version, two QRects, screen, two flags
    qint32 width;
    QDataStream(blob.mid(widthAt, 4)) >> width;
    QByteArray doubled;
    QDataStream(&doubled, QIODevice::WriteOnly) << qint32(width * 2);
    return blob.replace(widthAt, 4, doubled);
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    settings()->clear();

    HTTraQt *w = open();
    check(w->isMaximized(), "the first run is not maximized");

    QWidget other;
    other.show();
    other.activateWindow();
    QApplication::processEvents();
    w->hide(); // as the tray does
    QMetaObject::invokeMethod(w, "restoreWindow");
    QApplication::processEvents();
    check(w->isVisible() && w->isMaximized(), "the tray does not give back a maximized window");
    other.activateWindow(); // the window stays open behind another one
    QApplication::processEvents();
    QMetaObject::invokeMethod(w, "restoreWindow");
    QApplication::processEvents();
    check(QApplication::activeWindow() == w, "the tray does not bring a window behind another one to the front");

    // At the end of a mirror the window comes back from the tray, but keys typed in another program stay there.
    attentionAlert = countAlert;
    other.activateWindow();
    QApplication::processEvents();
    w->hide();
    // The offscreen platform activates every window it shows, so read the request the real platforms honour.
    bool quietShow = false;
    ShowWatcher watcher(quietShow);
    w->windowHandle()->installEventFilter(&watcher);
    w->currentTab = 4; // a mirror ends on the progress page
    QMetaObject::invokeMethod(w, "threadFinished");
    QApplication::processEvents();
    w->windowHandle()->removeEventFilter(&watcher);
    check(w->isVisible() && quietShow && !w->windowHandle()->property("_q_showWithoutActivating").toBool() && alerts == 1,
          "the end of a mirror does not show the window without the focus and ask for attention");

#ifdef Q_OS_WIN
    const bool keepsMaximized = true;
#else
    const bool keepsMaximized = false;
#endif
    check(HTTraQt::staysInTrayAtMirrorEnd(Qt::WindowMaximized) == keepsMaximized && HTTraQt::staysInTrayAtMirrorEnd(Qt::WindowMinimized) == keepsMaximized
          && !HTTraQt::staysInTrayAtMirrorEnd(Qt::WindowNoState), "a maximized or minimized window does not stay in the tray at the end of a mirror on Windows only");

    // One click on the tray icon restores the window, as on Windows and KDE, but on macOS it opens the menu.
    other.activateWindow(); // offscreen activates any window it shows, so keep this one open behind another
    QApplication::processEvents();
    QMetaObject::invokeMethod(w, "iconActivated", Q_ARG(QSystemTrayIcon::ActivationReason, QSystemTrayIcon::Trigger));
    QApplication::processEvents();
#ifdef Q_OS_MACOS
    check(QApplication::activeWindow() != w, "one click on the macOS menu bar icon restores the window instead of opening the menu");
#else
    check(QApplication::activeWindow() == w, "one click on the tray icon does not restore the window");
#endif
    other.hide();

    const QMenu *trayMenu = w->findChild<QMenu *>("trayIconMenu");
    check(trayMenu != nullptr, "the tray menu is not built without a system tray");
    const QList<QAction *> tray = trayMenu != nullptr ? trayMenu->actions() : QList<QAction *>();
    check(tray.size() >= 3 && tray.mid(tray.size() - 3) == QList<QAction *> {w->findChild<QAction *>("trayAboutAct"), w->pauseOptAct, w->findChild<QAction *>("trayExitAct")},
          "the tray menu does not end with About, Pause and Exit");
    w->setWindowState(Qt::WindowMaximized | Qt::WindowMinimized);
    w->hide();
    QMetaObject::invokeMethod(w, "restoreWindow");
    QApplication::processEvents();
    check(!w->isMinimized() && w->isMaximized(), "the tray does not un-minimize a maximized window");
    check(unmaximizedSize(w) == QSize(840, 640), "the first run does not un-maximize to 840x640");
    w->showMaximized();
    closeWindow(w);

    w = open();
    check(w->isMaximized(), "a window closed maximized does not reopen maximized");
    w->showNormal();
    w->resize(w->minimumSizeHint() + QSize(40, 30));
    QApplication::processEvents();
    const QSize size = w->size();
    QList<int> panes = w->splitter_2->sizes();
    const int treeWidth = panes.value(0) + 20;
    panes[1] -= 20;
    panes[0] = treeWidth;
    w->splitter_2->setSizes(panes);
    closeWindow(w);

    w = open();
    check(!w->isMaximized(), "a window closed at normal size reopens maximized");
    check(w->size() == size, "a window closed at normal size does not keep its size");
    check(w->splitter_2->sizes().value(0) == treeWidth, "the tree pane does not keep its width");
    w->showMaximized();
    QApplication::processEvents();
    QMetaObject::invokeMethod(w, "sessionEnding");
    check(settings()->value("geometry").toByteArray() == w->saveGeometry(), "the end of the session does not save the window");
    closeWindow(w);

    // Qt drops a geometry from another screen, so the window must fall back to the first run.
    const QByteArray blob = settings()->value("geometry").toByteArray();
    check(!w->restoreGeometry(otherScreen(blob)), "the test blob is not refused");
    settings()->setValue("geometry", otherScreen(blob));
    settings()->sync();
    w = open();
    check(w->isMaximized(), "a geometry from another screen does not fall back to maximized");
    check(unmaximizedSize(w) == QSize(840, 640),
          "a geometry from another screen does not fall back to 840x640");
    closeWindow(w);

    // Older versions saved only the position and the size.
    const QSize oldSize = w->minimumSizeHint() + QSize(20, 10);
    const QPoint oldPos(30, 40);
    settings()->remove("geometry");
    settings()->setValue("size", oldSize);
    settings()->setValue("pos", oldPos);
    settings()->sync();
    w = open();
    check(!w->isMaximized() && w->size() == oldSize, "the size saved by an older version is lost");
    check(w->pos() == oldPos, "the position saved by an older version is lost");

    // A page collapsed in a saved state, as an earlier build allowed, must come back.
    w->splitter_2->setCollapsible(1, true);
    w->splitter_2->setSizes({w->width(), 0});
    check(w->splitter_2->sizes().value(1) == 0, "the page did not collapse before exit");
    closeWindow(w);
    w = open();
    QApplication::processEvents();
    check(w->splitter_2->sizes().value(1) > 0, "a page collapsed at exit stays hidden");

    // Windows fonts are wider, so a version on one line grew the window past its saved size.
    const int width = w->width();
    static_cast<StartTab *>(w->widgets[0])->l_version->setText(QStringLiteral("3.53.0-dev (b696c848) ").repeated(8));
    fitScrollArea(w->pagesScroll);
    check(w->width() == width, "a long version widens the window");

    if (failures == 0) {
        std::printf("windowstate: all checks passed\n");
    }

    std::fflush(stdout);
    std::_Exit(failures == 0 ? 0 : 1); // the main windows are not torn down
}
