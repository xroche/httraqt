// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The folder tree: it shows the project after the project page, the status bar shows its selection, F6 leaves it.

#include <cstdio>
#include <cstdlib>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QTreeView>
#include "httraqt.h"

namespace
{
enum Page { Start, NewProject, Options }; // order of HTTraQt::widgets

HTTraQt *app;

[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: %s\n", why);
    std::fflush(nullptr);
    std::_Exit(1);
}

QAction *actionFor(const QKeySequence &key)
{
    for (QAction *a : app->actions()) {
        if (a->shortcut() == key) {
            return a;
        }
    }

    fail("no action has the pane key");
}

void run()
{
    const QString base = QCoreApplication::applicationDirPath() + "/treepane-base";
    QDir(base).removeRecursively();

    if (!QDir().mkpath(base + "/other")) {
        fail("cannot create the base folder");
    }

    app->activatePage(NewProject);
    app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
    app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("proj");
    app->activatePage(Options);

    if (app->currentTab != Options) {
        fail("the project page refused the project");
    }

    QTreeView *tree = app->dirView;
    const QModelIndex project = app->dModel.index(base + "/proj");

    if (!project.isValid() || !tree->isExpanded(project)) {
        fail("the tree does not show the project folder after the project page");
    }

    tree->setCurrentIndex(project);

    if (app->statusBar()->currentMessage() != QDir::toNativeSeparators(base + "/proj")) {
        fail("the status bar does not show the selected folder");
    }

    QAction *next = actionFor(QKeySequence(Qt::Key_F6));
    QAction *prev = actionFor(QKeySequence(Qt::SHIFT | Qt::Key_F6));
    tree->setFocus();
    next->trigger();

    if (!app->widgets[Options]->isAncestorOf(app->focusWidget())) {
        fail("F6 in the tree does not go to the wizard page");
    }

    prev->trigger();

    if (app->focusWidget() != tree) {
        fail("Shift+F6 in the wizard does not go to the tree");
    }

    next->trigger();
    next->trigger();

    if (app->focusWidget() != tree) {
        fail("F6 in the wizard does not go to the tree");
    }

    std::printf("treepane: all checks passed\n");
    std::fflush(nullptr);
    std::_Exit(0); // the main window is not torn down
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    app = new HTTraQt(0, Qt::Window);
    app->show();
    app->activateWindow();

    QTimer boxes;
    QObject::connect(&boxes, &QTimer::timeout, [] {
        if (qobject_cast<QMessageBox *>(QApplication::activeModalWidget()) != nullptr) {
            fail("a message box came up");
        }
    });
    boxes.start(50);

    QTimer::singleShot(0, app, run);
    QTimer::singleShot(60000, app, [] {
        fail("timed out");
    });
    return qapp.exec();
}
