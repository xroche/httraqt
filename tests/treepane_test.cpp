// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the tree, the status bar path, F6 and the Show project tree item.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTest>
#include <QTimer>
#include <QTreeView>
#include "httraqt.h"
#include "buttonPanel.h"
#include "StartTab.h"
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

    // The welcome page's only control is the banner.
    tree->setFocus();
    press(Qt::Key_F6);

    if (app->focusWidget() != static_cast<StartTab *>(app->widgets[Start])->bannerButton) {
        fail("F6 on the welcome page does not go to the banner");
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

    pageNext->setFocus();
    press(Qt::Key_F6);

    if (app->focusWidget() != tree) {
        fail("F6 on the Next button does not go to the tree");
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

    // Tab passes over an empty tree, which would show no focus, in both directions.
    const QString empty = testDir() + "/treepane-empty";

    if (!QDir().mkpath(empty)) {
        fail("cannot create the empty folder");
    }

    QWidget *before = app->buttonsWidget->helpButton;

    for (const QString &root : {base, empty}) {
        app->setDirViewRoot(root);
        before->setFocus();
        press(Qt::Key_Tab);
        QWidget *after = app->focusWidget();
        press(Qt::Key_Tab, Qt::ShiftModifier);

        if (root == base && after != tree) {
            fail("Tab does not stop on a tree with folders");
        }

        if (root == empty && (after == tree || after == before)) {
            fail("Tab stops on an empty tree");
        }

        if (app->focusWidget() != before) {
            fail("Shift+Tab does not come back from where Tab went");
        }
    }

    // Tab stops on the tree when a folder appears, and skips it when the folder goes.
    const auto tabStops = [tree, before] {
        before->setFocus();
        press(Qt::Key_Tab);
        return app->focusWidget() == tree;
    };
    const QString sub = empty + "/new";

    if (!QDir().mkpath(sub) || !QTest::qWaitFor(tabStops, 10000)) {
        fail("Tab does not stop on a tree that gained a folder");
    }

    if (!QDir().rmdir(sub) || !QTest::qWaitFor([&] { return !tabStops(); }, 10000)) {
        fail("Tab stops on a tree that lost its last folder");
    }

    // A base path typed on the wizard page updates the tree's Tab stop too.
    basePath->setText(empty);
    basePath->setText(base);

    if (!tabStops()) {
        fail("Tab does not stop on a tree with folders after the base path changed");
    }

    basePath->setText(empty);

    if (tabStops()) {
        fail("Tab stops on an empty tree after the base path changed");
    }

    // F6 passes over the empty tree, but a click still focuses it.
    before->setFocus();
    press(Qt::Key_F6);

    if (app->focusWidget() == tree) {
        fail("F6 goes to an empty tree");
    }

    tree->clearFocus();
    QTest::mouseClick(tree->viewport(), Qt::LeftButton);

    if (app->focusWidget() != tree) {
        fail("a click does not focus the empty tree");
    }

    app->setDirViewRoot(base);

    if (tree->header()->textElideMode() != Qt::ElideMiddle) {
        fail("a long base path in the tree header is cut with no ellipsis");
    }

    // Window > Show project tree closes and reopens the pane without a drag.
    QSplitter *split = app->splitter_2;
    split->setSizes({split->sizes().value(0) - 40, split->sizes().value(1) + 40}); // This width differs from the size hint.
    const int width = split->sizes().value(0);
    emit app->menuWindow->aboutToShow();

    if (width <= 0) {
        fail("the tree is closed before the test closes it");
    }

    if (!app->treeAct->isChecked()) {
        fail("the menu does not check Show project tree while the tree is open");
    }

    tree->setFocus();
    app->treeAct->trigger();

    if (split->sizes().value(0) != 0 || app->focusWidget() == tree || app->focusWidget() == nullptr) {
        fail("closing the tree leaves it open, or leaves the focus in it");
    }

    tree->setFocusPolicy(Qt::StrongFocus);
    app->splitter_2->splitterMoved(0, 1); // a drag rechecks the closed tree's focus

    if (tree->focusPolicy() != Qt::NoFocus) {
        fail("Tab can reach the closed tree");
    }

    press(Qt::Key_F6);
    press(Qt::Key_F6);

    if (app->focusWidget() == tree) {
        fail("F6 goes into the closed tree");
    }

    emit app->menuWindow->aboutToShow();

    if (app->treeAct->isChecked()) {
        fail("the menu checks Show project tree while the tree is closed");
    }

    app->treeAct->trigger();

    if (split->sizes().value(0) != width) {
        fail("reopening the tree does not give back its width");
    }

    if (!(tree->focusPolicy() & Qt::TabFocus)) {
        fail("the reopened tree takes no Tab focus");
    }

    app->treeWidth = 0; // A restart forgets the width.
    split->setSizes({0, split->sizes().value(0) + split->sizes().value(1)}); // Dragging the tree shut does this.
    emit app->menuWindow->aboutToShow();
    app->treeAct->trigger();

    if (split->sizes().value(0) <= 0) {
        fail("the menu does not reopen a tree that was dragged shut");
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
