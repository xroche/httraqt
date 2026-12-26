// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The menus, the help links and the banner must act as WinHTTrack's do.

#include <cstdio>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMessageBox>
#include <QMouseEvent>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStatusTipEvent>
#include <QTemporaryDir>
#include <QTimer>
#include "httraqt.h"
#include "version.h"
#include "AboutDialog.h"
#include "buttonPanel.h"
#include "StartTab.h"

static int failures = 0;
static QStringList boxes;
static QList<QUrl> opened;
static bool browserWorks = true;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static bool fakeOpener(const QUrl &url)
{
    opened << url;
    return browserWorks;
}

static void click(QWidget *w)
{
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(5, 5), QPointF(5, 5), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(w, &release);
}

// Returns @p menu's actions, with a null pointer for each separator.
static QList<QAction *> entries(QMenu *menu)
{
    QList<QAction *> list;

    for (QAction *a : menu->actions()) {
        list << (a->isSeparator() ? nullptr : a);
    }

    return list;
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        if (QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << m->text();
            m->accept();
        }
    });
    answer.start(50);

    // The keys stay when a catalog moves or drops the text after the tab.
    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly), "write the catalog");
    catalog.write("LANGUAGE_NAME\nTest\nNew project\\tCtrl+N\nNouveau\\tCtrl+M\n&Open...\\tCtrl+O\n&Ouvrir...\nReady\nPret\n");
    catalog.close();
    cTranslator tr;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->urlOpener = fakeOpener;
    // The constructor loads the locale's catalog, so ours goes in after it.
    expect(tr.loadTranslation(catalog.fileName()), "load the catalog");
    app->translateActions();
    expect(app->newProjAct->text() == "Nouveau" && app->newProjAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_N),
           "New project keeps Ctrl+N");
    expect(app->openProjAct->text() == "&Ouvrir..." && app->openProjAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_O),
           "Open keeps Ctrl+O");

    // A cleared status tip gives back WinHTTrack's "Ready", in the user's language.
    QStatusTipEvent tip("a tip");
    QApplication::sendEvent(app, &tip);
    expect(app->statusBar()->currentMessage() == "a tip", "the status bar shows a status tip");
    QStatusTipEvent noTip(QString{});
    QApplication::sendEvent(app, &noTip);
    expect(app->statusBar()->currentMessage() == "Pret", "the status bar says Ready once the tip is gone");
    tr.loadTranslation(dir.filePath("none.txt"));
    app->translateActions();

    // WinHTTrack greys the Mirror and Log titles unless a mirror runs.
    app->activatePage(0);
    expect(!app->menuMirror->isEnabled() && !app->menuLog->isEnabled(), "the start page greys Mirror and Log");
    app->pauseOptAct->setEnabled(true);
    app->viewLogAct->setEnabled(true);
    expect(app->menuMirror->isEnabled() && app->menuLog->isEnabled(), "an enabled item enables its menu");
    app->activatePage(5);
    expect(!app->menuMirror->isEnabled() && !app->menuLog->isEnabled(), "the end page greys Mirror and Log");

    // WinHTTrack.rc's order, plus HTTraQt's end-of-mirror notice and Language menu.
    QList<QAction *> prefs = entries(app->menuPreferences);
    expect(prefs.size() == 9 && prefs.last() && prefs.last()->menu(), "Preferences ends with the Language menu");
    prefs.removeLast();
    expect(prefs == QList<QAction *>() << app->loadDefOptAct << app->saveOptAct << app->resetOptToDefAct << nullptr
           << app->loadOptAct << app->saveOptAsAct << nullptr << app->endNoticeAct, "Preferences has WinHTTrack's order");
    expect(entries(app->menuMirror) == QList<QAction *>() << app->modifyOptAct << nullptr << app->pauseOptAct,
           "Mirror has WinHTTrack's order");
    expect(entries(app->menuLog) == QList<QAction *>() << app->viewLogAct << app->viewErrLogAct << nullptr << app->viewTransferAct,
           "Log has WinHTTrack's order");
    expect(app->checkAct->text() == "Check program updates..." && app->checkAct->statusTip() == "Check program updates...",
           "the Help item that opens the update check says so");

    // The banners open www.httrack.com.
    opened.clear();
    click(static_cast<StartTab *>(app->widgets[0])->label);
    expect(opened == QList<QUrl>() << QUrl("https://www.httrack.com"), "the welcome banner opens www.httrack.com");
    AboutDialog *about = new AboutDialog(app);
    opened.clear();
    click(about->label_2);
    expect(opened == QList<QUrl>() << QUrl("https://www.httrack.com"), "the About banner opens www.httrack.com");
    expect(about->label->text().contains("Engine and interfaces: Xavier Roche<br>")
           && about->label->text().contains("<br>Qt interface: Eduard Kalinowski and Xavier Roche"), "About credits the Qt interface");
    expect(about->label->text().startsWith(QString("HTTraQt Website Copier v.") + HTTQTVERSION + "<br>"), "About names the program without Qt4/Qt5");
    expect(about->label->text().contains("<a href=\"https://www.httrack.com\">"), "About links to the https site");
    delete about;

    // Say so when no browser opens.
    browserWorks = false;
    boxes.clear();
    QMetaObject::invokeMethod(app, "contens");
    QMetaObject::invokeMethod(app, "stepByStep");
    app->buttonsWidget->onHelp();
    expect(boxes == QStringList() << "Unable to find Help files!" << "Unable to find Help files!" << "Unable to find Help files!",
           "help says that it found no help");
    boxes.clear();
    opened.clear();
    QMetaObject::invokeMethod(app, "checkUpdates");
    expect(boxes.size() == 1 && opened.size() == 1 && boxes[0] == "Cannot open a web browser for " + opened[0].toDisplayString(),
           "the update check says that no browser opened");
    browserWorks = true;
    boxes.clear();
    QMetaObject::invokeMethod(app, "contens");
    QMetaObject::invokeMethod(app, "checkUpdates");
    expect(boxes.isEmpty(), "no message when the browser opens");

    // File > Browse sites says so when no browser opens.
    browserWorks = false;
    boxes.clear();
    opened.clear();
    QMetaObject::invokeMethod(app, "browseSites");
    expect(boxes.size() == 1 && opened.size() == 1 && boxes[0] == "Cannot open a web browser for " + opened[0].toDisplayString(),
           "Browse sites says that no browser opened");
    browserWorks = true;

    delete app;

    if (failures == 0) {
        std::printf("menus: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
