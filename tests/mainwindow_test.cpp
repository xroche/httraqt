// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the main window against WinHTTrack: Quit, File > New, accelerators, no toolbar, the icon and banner,
// the URL box height, Next greyed without a name, the focus each page starts with, Tab, and Enter.
// With the argument "start", the window is closed on the welcome page instead.

#include <cstdio>
#include <cstdlib>
#include <QFocusEvent>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QAbstractItemView>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStandardPaths>
#include <QTest>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QToolBar>
#include "httraqt.h"
#include "buttonPanel.h"
#include "NewProjTab.h"
#include "testdir.h"
#include "altletter.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm }; // order of HTTraQt::widgets
enum Step {
    NewOnStart, CheckNewOnStart, ToNewProject, NewOnNewProject, BackToNewProject, CloseOnNewProject, AnswerNo,
    ToOptions, ToConfirm, CloseOnConfirm, BackToOptions, BackToProject, NewAfterProject, ToOptionsAgain, CloseOnOptions, Quitting
};

HTTraQt *app;
int step = NewOnStart;
QElapsedTimer sinceStep;
QString spawned; // a second program creates this file

[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: step %d: %s\n", step, why);
    std::fflush(nullptr);
    std::_Exit(1);
}

void next()
{
    step++;
    sinceStep.restart();
}

QMessageBox *question()
{
    return qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
}

void clickNext()
{
    QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click);
}

void clickBack()
{
    QTimer::singleShot(0, app->buttonsWidget->backButton, &QAbstractButton::click);
}

QComboBox *projectBox(const char *name)
{
    return app->widgets[NewProject]->findChild<QComboBox *>(name);
}

/// Fails unless the focus is on @p w, the field WinHTTrack's page starts in.
void expectFocus(QWidget *w, const char *why)
{
    if (app->focusWidget() != w) {
        std::printf("focus is on %s, active window %p, app %p, app focus %s\n", app->focusWidget() ? qPrintable(app->focusWidget()->objectName()) : "nothing",
                    (void *) QApplication::activeWindow(), (void *) app, QApplication::focusWidget() ? qPrintable(QApplication::focusWidget()->objectName()) : "nothing");
        fail(why);
    }
}

/// Fails unless Tab follows WinHTTrack's order, then the wizard buttons, the tree and back to the URL box.
/// The login button is hidden without a login backend, so only the login builds check its place.
void checkUrlTabOrder()
{
    QWidget *page = app->widgets[Options];
    QTextEdit *box = page->findChild<QTextEdit *>("textEdit");
    box->setPlainText("http://127.0.0.1:1/");
    QStringList expected = {"comboAction", "label04", "label05_2", "loginButton", "label1286", "label12", "label01",
                            "backButton", "nextButton", "stopButton", "helpButton", "dirView", "textEdit"};

    if (!page->findChild<QWidget *>("loginButton")->isVisible()) {
        expected.removeAll("loginButton");
    }

    for (const QString &name : expected) {
        QTest::keyClick(app->focusWidget(), Qt::Key_Tab);
        const QString got = app->focusWidget() ? app->focusWidget()->objectName() : "nothing";

        if (got != name) {
            std::printf("expected %s, focus is on %s\n", qPrintable(name), qPrintable(got));
            fail("Tab left the URL page's order");
        }
    }

    box->setFocus(Qt::OtherFocusReason);
}

/// Sends Enter where a real keyboard does, to the focused widget, then checks the page it lands on.
void pressEnter(QWidget *focus, Qt::Key key, Qt::KeyboardModifiers mods, int page, const char *why)
{
    focus->setFocus(Qt::OtherFocusReason);
    expectFocus(focus, "the key cannot be sent there");
    QTest::keyClick(app->focusWidget(), key, mods);

    if (app->currentTab != page) {
        std::printf("on page %d\n", app->currentTab);
        fail(why);
    }
}

/// Enter types in the URL box, stays in the tree, presses a focused button, and otherwise presses Next once.
void checkEnter()
{
    QTextEdit *box = app->widgets[Options]->findChild<QTextEdit *>("textEdit");
    box->setPlainText("http://127.0.0.1:1/");
    box->moveCursor(QTextCursor::End);
    box->setFocus(Qt::OtherFocusReason);
    QTest::keyClick(box, Qt::Key_Return);

    if (app->currentTab != Options || box->toPlainText() != "http://127.0.0.1:1/\n") {
        fail("Enter in the URL box did not type a new line");
    }

    QPushButton *back = app->buttonsWidget->backButton;
    QComboBox *name = projectBox("comboProjName");
    pressEnter(app->dirView, Qt::Key_Return, Qt::NoModifier, Options, "Enter in the tree pressed Next");
    pressEnter(back, Qt::Key_Return, Qt::ControlModifier, Options, "Ctrl+Enter pressed a button");
    pressEnter(back, Qt::Key_Return, Qt::NoModifier, NewProject, "Enter on the focused Back button did not go back");

    // The URL box holds an address, so a second Next would leave the URL page.
    name->setEditText("enter-new-name");
    pressEnter(name, Qt::Key_Return, Qt::NoModifier, Options, "Enter in a new project name did not press Next once");
    back->click();
    // Back lists the project just made, so the name now matches an item, which the box keeps Enter for.
    pressEnter(name, Qt::Key_Return, Qt::NoModifier, Options, "Enter in an existing project name did not press Next");
    back->click();
    pressEnter(projectBox("comboProjCat"), Qt::Key_Enter, Qt::KeypadModifier, Options,
               "keypad Enter in the category did not press Next once");
    back->click();
    QLineEdit *basePath = app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath");
    basePath->setFocus(Qt::OtherFocusReason);
    QKeyEvent held(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QString(), true);
    QApplication::sendEvent(basePath, &held);

    if (app->currentTab != NewProject) {
        fail("a held Enter pressed Next");
    }

    // Changing the base folder refills the name box, which greys Next for a moment.
    app->buttonsWidget->nextButton->setFocus(Qt::OtherFocusReason);
    expectFocus(app->buttonsWidget->nextButton, "Next cannot take the focus");
    basePath->setText(basePath->text() + "/");

    if (app->focusWidget() == app->buttonsWidget->stopButton) {
        fail("a refilled name box left the focus on Cancel");
    }

    name->setEditText("mainwindow"); // The later steps expect this project.
    pressEnter(basePath, Qt::Key_Return, Qt::NoModifier, Options, "Enter in the base folder did not press Next");
}

/// After an error box, the focus is on the field to correct, as WinHTTrack does.
void checkProjectErrors()
{
    QLineEdit *basePath = app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath");
    NewProjTab *page = static_cast<NewProjTab *>(app->widgets[NewProject]);
    const QString oldBase = basePath->text();
    QString boxText;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [&boxText] {
        if (QMessageBox *m = question()) {
            boxText = m->text() + (m->icon() == QMessageBox::Warning ? "" : " (not a Warning icon)");
            m->accept();
        }
    });
    answer.start(50);
    const auto expectBox = [&boxText](const QString & want, const char *why) {
        if (boxText != want) {
            fail(why);
        }

        boxText.clear();
    };

    basePath->setText("");
    app->dirView->setFocus(Qt::OtherFocusReason);
    page->testIt();
    expectFocus(basePath, "an empty base folder did not focus it");
    expectBox(app->translate(_BASEPATH_EMPTY), "an empty base folder did not say so");

    // A file in the way stops each folder from being created.
    const QString blocker = oldBase + "/errors-blocker";
    QFile blockerFile(blocker);

    if (!QDir().mkpath(oldBase) || !blockerFile.open(QIODevice::WriteOnly)) {
        fail("cannot create a file in the base folder");
    }

    blockerFile.close();
    basePath->setText(blocker + "/base");
    app->dirView->setFocus(Qt::OtherFocusReason);
    page->testIt();
    expectFocus(basePath, "a base folder that cannot be made did not focus it");
    expectBox(QString(app->translate(_MKDIR_FAILED)).arg(QDir::toNativeSeparators(blocker + "/base")),
              "a base folder that cannot be made did not name it");

    basePath->setText(oldBase);
    projectBox("comboProjName")->setEditText("errors-blocker");
    app->dirView->setFocus(Qt::OtherFocusReason);
    page->testIt();
    expectFocus(projectBox("comboProjName"), "a project folder that cannot be made did not focus the name");
    expectBox(QString(app->translate(_MKDIR_FAILED)).arg(QDir::toNativeSeparators(oldBase + "/errors-blocker/hts-cache/")),
              "a project folder that cannot be made did not name it");
    QFile::remove(blocker);

    projectBox("comboProjName")->setEditText("");
    app->dirView->setFocus(Qt::OtherFocusReason);
    page->testIt();
    expectFocus(projectBox("comboProjName"), "a missing name did not focus it");
    expectBox(app->translate(_TYPENEWPROJ), "a missing name did not say so");
}

/// Leaving the name box keeps a typed name that differs from a project only by case.
void checkNameCase()
{
#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
    QComboBox *name = projectBox("comboProjName");
    name->addItem("casecheck");
    name->setEditText("CaseCheck");
    app->activateWindow();

    if (!QTest::qWaitForWindowActive(app)) {
        fail("the window cannot be activated");
    }

    name->setFocus(Qt::OtherFocusReason);
    expectFocus(name, "the name box did not take the focus");
    QLineEdit *basePath = app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath");
    basePath->setFocus(Qt::OtherFocusReason);
    expectFocus(basePath, "the base folder did not take the focus");
    const QString kept = name->currentText();
    name->removeItem(name->findText("casecheck"));
    name->setEditText("");

    if (kept != "CaseCheck") {
        fail("leaving the name box switched the typed project to another case");
    }
#else
    std::printf("SKIP: project names ignore case on this system\n");
#endif
}

/// The confirm page focuses "save settings only" when that is the checked choice.
void checkConfirmSave()
{
    QRadioButton *start = app->widgets[Confirm]->findChild<QRadioButton *>("radioStart");
    QRadioButton *save = app->widgets[Confirm]->findChild<QRadioButton *>("radioSave");
    save->setChecked(true);
    start->setFocus(Qt::OtherFocusReason);
    app->activatePage(Confirm);
    expectFocus(save, "the confirm page did not focus the checked choice");
    start->setChecked(true);
    start->setFocus(Qt::OtherFocusReason);
}

/// With no usable project name, Next is greyed and the info box asks for one, as in WinHTTrack.
void checkEmptyName()
{
    QLabel *info = app->widgets[NewProject]->findChild<QLabel *>("label03");
    QLabel *label = app->widgets[NewProject]->findChild<QLabel *>("label01");
    QLineEdit *basePath = app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath");
    projectBox("comboProjName")->setEditText("usable");
    info->setText("stale");
    label->setText("stale");

    for (const char *name : {"", "  ", ".."}) {
        projectBox("comboProjName")->setEditText(name);

        if (app->buttonsWidget->nextButton->isEnabled() || info->text() != app->translate(_TYPENEWPROJ)
                || noAlt(label->text()) != app->translate(_PROJNAME)
                || projectBox("comboProjName")->accessibleDescription() != app->translate(_TYPENEWPROJ).simplified()) {
            fail("Next is not greyed, or the info box and the name field do not ask for a name");
        }
    }

    projectBox("comboProjName")->setEditText("usable");

    if (!projectBox("comboProjName")->accessibleDescription().isEmpty()) {
        fail("a usable name still asks for a name");
    }

    QLabel *instruction = app->widgets[NewProject]->findChild<QLabel *>("labelInstruction");

    if (instruction == nullptr || instruction->text() != app->translate(_TYPENEWPROJ).simplified()
            || instruction->y() >= label->y()) {
        fail("the project page has no instruction line on top");
    }

    // " ." is a project in the old base folder only, and Next must judge the typed one.
    const QString oldBase = basePath->text();
    QDir().mkpath(app->currentWorkDir + "/ ./hts-cache");
    basePath->setText(app->currentWorkDir + "/missing");
    projectBox("comboProjName")->setEditText(" .");
    const bool greyed = !app->buttonsWidget->nextButton->isEnabled();
    QDir(app->currentWorkDir + "/ .").removeRecursively();
    projectBox("comboProjName")->setEditText("");
    basePath->setText(oldBase);

    if (!greyed) {
        fail("Next judged the name against another base folder than the typed one");
    }
}

/// The URL box takes the page's free height, as in WinHTTrack, and the rows under it stay in view.
void checkUrlBox()
{
    QWidget *page = app->widgets[Options];
    QTextEdit *box = page->findChild<QTextEdit *>("textEdit");
    QWidget *lastRow = page->findChild<QWidget *>("label01");
    QWidget *viewport = app->pagesScroll->viewport();

    if (box->height() * 3 < page->height()) {
        fail("the URL box is less than a third of the page high");
    }

    if (app->pagesScroll->verticalScrollBar()->isVisible()
            || lastRow->mapTo(viewport, QPoint(0, lastRow->height())).y() > viewport->height()) {
        fail("the URL page scrolls, or Set options is out of view");
    }
}

/// Closes the window and answers No to the question about losing changed input, which must come.
bool closeAndRefuse(bool closed, const char *why)
{
    if (!closed) {
        QTimer::singleShot(0, app, &QWidget::close);
        return false;
    }

    if (QMessageBox *q = question()) {
        if (q->text() != app->translate(_DISCARD_CHANGES) || q->defaultButton() != q->button(QMessageBox::No)) {
            fail("Quit asked something else than the discard question, or not with No as default");
        }

        q->button(QMessageBox::No)->click();
        return true;
    }

    if (sinceStep.elapsed() >= 3000) {
        fail(why);
    }

    return false;
}

void tick(const QString &base)
{
    if (sinceStep.elapsed() > 30000) {
        fail("timed out");
    }

    switch (step) {
    case NewOnStart:
        expectFocus(app->buttonsWidget->nextButton, "the welcome page did not focus Next");

        for (const char *sheet : {"progressSheet", "failedSheet"}) {
            if (app->widgets[4]->findChild<QAbstractItemView *>(sheet)->tabKeyNavigation()) {
                fail("Tab walks the cells of a progress table and never leaves it");
            }
        }

        app->newProjAct->trigger();
        next();
        break;

    case CheckNewOnStart:
        if (sinceStep.elapsed() >= 1500) {
            if (QFile::exists(spawned) || app->currentTab != Start) {
                fail("New on the welcome page did not reuse the window");
            }

            clickNext();
            next();
        }

        break;

    case ToNewProject:
        if (app->currentTab == NewProject) {
            projectBox("comboProjName")->setEditText("halftyped");
            projectBox("comboProjCat")->setEditText("halfcat");
            app->newProjAct->trigger();
            next();
        }

        break;

    case NewOnNewProject:
        if (app->currentTab != Start) {
            fail("New before a project is open did not go back to the welcome page");
        }

        expectFocus(app->buttonsWidget->nextButton, "back on the welcome page, Next has no focus");

        clickNext();
        next();
        break;

    case BackToNewProject:
        if (app->currentTab == NewProject) {
            expectFocus(projectBox("comboProjName"), "Next to the project page did not focus the name");
            if (projectBox("comboProjName")->currentText() == "halftyped" || projectBox("comboProjCat")->currentText() == "halfcat") {
                fail("New kept the half-typed project");
            }

            checkEmptyName();
            checkNameCase();
            checkProjectErrors();

            if (app->wizardInputChanged()) {
                fail("an untouched project page counts as changed");
            }

            // Changed options make Quit ask.
            app->SetProfile("Near", 1);
            closeAndRefuse(false, "");
            next();
        }

        break;

    case CloseOnNewProject:
        if (closeAndRefuse(true, "Quit on the project page did not ask")) {
            next();
        }

        break;

    case AnswerNo:
        if (app->currentTab != NewProject || QFile::exists(spawned)) {
            fail("No did not keep the window, or New started a second program");
        }

        app->SetProfile("Near", 0);

        app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
        projectBox("comboProjName")->setEditText("mainwindow");

        if (!app->buttonsWidget->nextButton->isEnabled()) {
            fail("Next stays greyed with a project name");
        }

        clickNext();
        next();
        break;

    case ToOptions:
        if (app->currentTab == Options) {
            if (app->urlsOrOptionsChanged()) {
                fail("an untouched URL page counts as changed");
            }

            expectFocus(app->widgets[Options]->findChild<QTextEdit *>("textEdit"), "the URL page did not focus the URL box");
            checkUrlTabOrder();
            checkEnter();
            checkUrlBox();
            app->currentWorkDir = base; // page 2 of a new project reloads the stored base folder
            app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText("http://127.0.0.1:1/");
            projectBox("comboProjName")->setEditText("");

            if (!app->buttonsWidget->nextButton->isEnabled()) {
                fail("the project name box greyed Next on another page");
            }

            projectBox("comboProjName")->setEditText("mainwindow");
            clickNext();
            next();
        }

        break;

    case ToConfirm:
        if (app->currentTab == Confirm) {
            expectFocus(app->widgets[Confirm]->findChild<QWidget *>("radioStart"), "the confirm page did not focus its choice");
            checkConfirmSave();
            // In the wizard, the tray Exit quits as File > Exit does.
            QTimer::singleShot(0, app->findChild<QAction *>("trayExitAct"), &QAction::trigger);
            next();
        }

        break;

    case CloseOnConfirm:
        if (closeAndRefuse(true, "the tray Exit on the confirm page did not ask")) {
            if (app->currentTab != Confirm) {
                fail("No to the tray Exit left the confirm page");
            }

            clickBack();
            next();
        }

        break;

    case BackToOptions:
        if (app->currentTab == Options) {
            expectFocus(app->widgets[Options]->findChild<QTextEdit *>("textEdit"), "Back to the URL page did not focus the URL box");
            clickBack();
            next();
        }

        break;

    case BackToProject:
        if (app->currentTab == NewProject) {
            if (QFile::exists(spawned)) {
                fail("a second program started too early");
            }

            expectFocus(projectBox("comboProjName"), "Back to the project page did not focus the name");

            if (projectBox("comboProjName")->lineEdit()->selectedText() != "mainwindow") {
                fail("the focused name is not selected, so typing would not replace it");
            }

            app->newProjAct->trigger();
            next();
        }

        break;

    case NewAfterProject:
        if (QFile::exists(spawned)) {
            if (app->currentTab != NewProject) {
                fail("New after a project was chosen left the page");
            }

            clickNext();
            next();
        } else if (sinceStep.elapsed() >= 10000) {
            fail("New after a project was chosen did not start a second program");
        }

        break;

    case ToOptionsAgain:
        if (app->currentTab == Options) {
            QTimer::singleShot(0, app->findChild<QAction *>("trayExitAct"), &QAction::trigger);
            next();
        }

        break;

    case CloseOnOptions:
        // The typed URL is still there, so Discard quits.
        if (QMessageBox *q = question()) {
            q->button(QMessageBox::Yes)->click();
            next();
        } else if (sinceStep.elapsed() >= 3000) {
            fail("Quit with typed URLs did not ask");
        }

        break;

    case Quitting:
        if (sinceStep.elapsed() >= 5000) {
            fail("Discard on the tray Exit did not quit");
        }

        break;

    default:
        break;
    }
}

void checkWindow()
{
#ifdef Q_OS_MACOS
    if (!app->modifyOptAct->shortcut().isEmpty()) {
        fail("Modify options takes Cmd+M from Minimize");
    }
#else
    if (app->modifyOptAct->shortcut() != QKeySequence(Qt::CTRL | Qt::Key_M)) {
        fail("Modify options has no Ctrl+M");
    }
#endif

    if (app->loadDefOptAct->shortcut() != QKeySequence(Qt::CTRL | Qt::Key_L)) {
        fail("Load default options has no Ctrl+L");
    }

    if (!app->findChildren<QToolBar *>().isEmpty()) {
        fail("the window has a toolbar");
    }

    for (int size : {16, 20, 24, 32, 48, 64, 128, 256}) {
        if (!app->windowIcon().availableSizes().contains(QSize(size, size))) {
            fail("the window icon misses one of its sizes");
        }
    }

    const QToolButton *bannerButton = app->widgets[Start]->findChild<QToolButton *>("bannerButton");
    const auto bannerAt = [bannerButton](qreal ratio) {
        return bannerButton->icon().pixmap(bannerButton->iconSize(), ratio).toImage().convertToFormat(QImage::Format_ARGB32);
    };
    const QImage one = QImage(":/icons/httrack-banner.png").convertToFormat(QImage::Format_ARGB32);
    const QImage two = QImage(":/icons/httrack-banner@2x.png").convertToFormat(QImage::Format_ARGB32);

    if (bannerButton->iconSize() != QSize(280, 70) || one.size() != QSize(280, 70) || bannerAt(1) != one || bannerAt(2) != two) {
        fail("the welcome page has no 280x70 banner drawn from its file at each pixel ratio");
    }

    for (QWidget *field : {app->widgets[NewProject]->findChild<QWidget *>("comboProjName"), app->widgets[NewProject]->findChild<QWidget *>("comboProjCat"),
                           app->widgets[NewProject]->findChild<QWidget *>("editBasePath"), app->widgets[Options]->findChild<QWidget *>("label1286")
                          }) {
        if (field == nullptr || field->maximumWidth() != QWIDGETSIZE_MAX) {
            fail("a text field of the first pages has a maximum width");
        }
    }

    // macOS draws a push button taller than its hint as a square bevel button.
    QWidget *panel = app->buttonsWidget;
    const int minHeight = panel->minimumHeight(), maxHeight = panel->maximumHeight();
    panel->setFixedHeight(200);
    panel->layout()->activate();

    for (QPushButton *b : panel->findChildren<QPushButton *>()) {
        if (b->isVisible() && b->height() != b->sizeHint().height()) {
            fail(qPrintable("the wizard button " + b->objectName() + " grows with the panel"));
        }
    }

    panel->setMinimumHeight(minHeight);
    panel->setMaximumHeight(maxHeight);
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    const QByteArray child = qgetenv("MAINWINDOW_TEST_SPAWNED");

    // File > New starts this same program, which only reports that it ran.
    if (!child.isEmpty()) {
        QFile f(QString::fromLocal8Bit(child));
        return f.open(QIODevice::WriteOnly) ? 0 : 1;
    }

    QApplication qapp(argc, argv);
    if (qEnvironmentVariableIsSet("FOCUS_TRACE")) {
        struct Trace : QObject {
            bool eventFilter(QObject *o, QEvent *e) override
            {
                const int t = e->type();
                if (t == QEvent::FocusIn || t == QEvent::FocusOut) {
                    std::printf("TRACE %s %s/%s reason %d step %d\n", t == QEvent::FocusIn ? "in" : "out", o->metaObject()->className(),
                                qPrintable(o->objectName()), (int) static_cast<QFocusEvent *>(e)->reason(), (int) step);
                } else if (t == QEvent::WindowActivate || t == QEvent::WindowDeactivate) {
                    std::printf("TRACE %s %s/%s step %d\n", t == QEvent::WindowActivate ? "activate" : "deactivate", o->metaObject()->className(),
                                qPrintable(o->objectName()), (int) step);
                }
                std::fflush(stdout);
                return false;
            }
        };
        qapp.installEventFilter(new Trace);
        std::printf("TRACE platform %s\n", qPrintable(QGuiApplication::platformName()));
    }
    const bool closeOnStart = argc > 1 && QByteArray(argv[1]) == "start";
    const QString base = testDir() + "/mainwindow-base" + (closeOnStart ? "-start" : "");
    QDir(base).removeRecursively();
    QDir().mkpath(base);
    spawned = base + "/spawned";
    qputenv("MAINWINDOW_TEST_SPAWNED", QFile::encodeName(spawned));

    app = new HTTraQt(0, Qt::Window);
    app->show();
    checkWindow();
    sinceStep.start();
    QTimer timer;

    if (closeOnStart) {
        step = CloseOnOptions; // the same check: the app must quit and never ask
        QTimer::singleShot(0, app, &QWidget::close);
        QObject::connect(&timer, &QTimer::timeout, &timer, [] {
            if (question() != nullptr) {
                fail("Quit on the welcome page asked");
            }

            if (sinceStep.elapsed() > 10000) {
                fail("Quit on the welcome page did not quit");
            }
        });
    } else {
        QObject::connect(&timer, &QTimer::timeout, &timer, [base] {
            tick(base);
        });
    }

    timer.start(100);
    qapp.exec();

    if (step != (closeOnStart ? CloseOnOptions : Quitting)) {
        fail("the app quit too early");
    }

    std::printf("mainwindow: all checks passed\n");
    std::fflush(stdout);
    std::_Exit(0); // the main window is not torn down
}
