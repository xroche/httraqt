// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the tree, the status bar path and F6.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTest>
#include <QTimer>
#include <QTreeView>
#include "httraqt.h"
#include "buttonPanel.h"
#include "testdir.h"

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

/// Presses @p key in the focused widget, as the user does.
void press(Qt::Key key, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QTest::keyClick(app->focusWidget(), key, mods);
}

void leaveProjectPage(const QString &base)
{
    app->activatePage(NewProject);
    app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
    app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText("proj");
    app->activatePage(Options);

    if (app->currentTab != Options) {
        fail("the project page refused the project");
    }
}

void run()
{
    QTreeView *tree = app->dirView;
    QWidget *pageNext = app->buttonsWidget->nextButton;

    // The welcome page has nothing to focus, so F6 goes to the wizard buttons.
    tree->setFocus();
    press(Qt::Key_F6);

    if (app->focusWidget() != pageNext) {
        fail("F6 on the welcome page does not go to the Next button");
    }

    press(Qt::Key_F6);

    if (app->focusWidget() != tree) {
        fail("F6 on the Next button does not go to the tree");
    }

    const QString base = testDir() + "/treepane-base";
    QDir(base).removeRecursively();

    for (int i = 0; i < 100; i++) { // pushes hts-cache out of view unless the tree scrolls to it
        if (!QDir().mkpath(base + QString::asprintf("/a%02d", i))) {
            fail("cannot create the base folder");
        }
    }

    leaveProjectPage(base);
    QApplication::processEvents();
    const QModelIndex cache = app->dModel.index(base + "/proj/hts-cache");

    if (!cache.isValid() || !tree->visualRect(cache).intersects(tree->viewport()->rect())) {
        fail("the tree does not show the project after the project page");
    }

    const QModelIndex project = app->dModel.index(base + "/proj");
    tree->setCurrentIndex(project);

    if (app->statusBar()->currentMessage() != QDir::toNativeSeparators(base + "/proj")) {
        fail("the status bar does not show the selected folder");
    }

    tree->setCurrentIndex(QModelIndex());

    if (app->statusBar()->currentMessage() != "Ready") {
        fail("the status bar keeps a path with nothing selected");
    }

    tree->setCurrentIndex(project);
    leaveProjectPage(base);

    if (app->statusBar()->currentMessage() != "Ready") {
        fail("the status bar keeps the path of a tree that was rebuilt");
    }

    // From a line edit of the project page, and back.
    app->activatePage(NewProject);
    QLineEdit *basePath = app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath");
    basePath->setFocus();
    press(Qt::Key_F6, Qt::ShiftModifier);

    if (app->focusWidget() != tree) {
        fail("Shift+F6 in a line edit does not go to the tree");
    }

    press(Qt::Key_F6);
    QWidget *first = app->focusWidget();

    if (!app->widgets[NewProject]->isAncestorOf(first)) {
        fail("F6 in the tree does not go to the wizard page");
    }

    // F6 skips a widget that is disabled, then one that is hidden.
    for (bool hide : {false, true}) {
        tree->setFocus();
        hide ? first->hide() : first->setEnabled(false);
        press(Qt::Key_F6);

        if (app->focusWidget() == first || !app->widgets[NewProject]->isAncestorOf(app->focusWidget())) {
            fail("F6 goes to a widget that cannot take the focus");
        }

        hide ? first->show() : first->setEnabled(true);
    }

    if (tree->header()->textElideMode() != Qt::ElideMiddle) {
        fail("a long base path in the tree header is cut with no ellipsis");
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

    if (!QTest::qWaitForWindowActive(app)) {
        fail("the window never became active");
    }

    QTimer boxes;
    QObject::connect(&boxes, &QTimer::timeout, &boxes, [] {
        if (qobject_cast<QMessageBox *>(QApplication::activeModalWidget()) != nullptr) {
            fail("a message box came up");
        }
    });
    boxes.start(50);

    QTimer::singleShot(0, app, run);
    return qapp.exec();
}
