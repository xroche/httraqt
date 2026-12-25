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
#include <QTemporaryDir>
#include <QTimer>
#include "httraqt.h"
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

static int indexOf(QMenu *menu, QAction *act)
{
    return int(menu->actions().indexOf(act));
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->urlOpener = fakeOpener;

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        if (QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << m->text();
            m->accept();
        }
    });
    answer.start(50);

    // Row 36: the keys stay when a catalog drops the text after the tab.
    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly), "write the catalog");
    catalog.write("LANGUAGE_NAME\nTest\nNew project\\tCtrl+N\nNouveau projet\n&Open...\\tCtrl+O\n&Ouvrir...\n");
    catalog.close();
    cTranslator tr;
    expect(tr.loadTranslation(catalog.fileName()), "load the catalog");
    app->translateActions();
    expect(app->newProjAct->text() == "Nouveau projet" && app->newProjAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_N),
           "New project keeps Ctrl+N");
    expect(app->openProjAct->text() == "&Ouvrir..." && app->openProjAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_O),
           "Open keeps Ctrl+O");
    tr.loadTranslation(dir.filePath("none.txt"));
    app->translateActions();
    expect(app->newProjAct->text() == "New project" && app->newProjAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_N),
           "English New project has Ctrl+N");

    // Row 44: WinHTTrack's menu order, and the banners open www.httrack.com.
    expect(indexOf(app->menuPreferences, app->saveOptAct) < indexOf(app->menuPreferences, app->resetOptToDefAct),
           "Save default options comes before Reset");
    expect(indexOf(app->menuLog, app->viewLogAct) < indexOf(app->menuLog, app->viewErrLogAct), "View log comes before View error log");
    opened.clear();
    click(static_cast<StartTab *>(app->widgets[0])->label);
    expect(opened == QList<QUrl>() << QUrl("http://www.httrack.com"), "the welcome banner opens www.httrack.com");
    AboutDialog *about = new AboutDialog(app);
    opened.clear();
    click(about->label_2);
    expect(opened == QList<QUrl>() << QUrl("http://www.httrack.com"), "the About banner opens www.httrack.com");
    delete about;

    // Row 35: say so when no browser opens.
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

    // Row 39: File > Browse sites opens the base folder's index, even with a project open.
    QTemporaryDir base;
    expect(QDir().mkpath(base.filePath("proj")), "mkpath proj");
    QFile top(base.filePath("index.html")), own(base.filePath("proj/index.html"));
    expect(top.open(QIODevice::WriteOnly) && own.open(QIODevice::WriteOnly), "write the indexes");
    top.close();
    own.close();
    app->currentWorkDir = base.path();
    app->currentProject = "proj";
    app->currentTab = 4;
    opened.clear();
    QMetaObject::invokeMethod(app, "browseSites");
    expect(opened == QList<QUrl>() << QUrl::fromLocalFile(base.filePath("index.html")), "Browse sites opens the top index");
    app->currentTab = 0;

    delete app;

    if (failures == 0) {
        std::printf("menus: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
