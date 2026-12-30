// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// F1 opens the help page of the current wizard step, or of the dialog that has one, and does nothing elsewhere.

#include <cstdio>
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QMessageBox>
#include <QPointer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <functional>
#include "httraqt.h"
#include "AboutDialog.h"
#include "InsertUrlDialog.h"
#include "BuildStringDialog.h"
#include "LogDialog.h"
#include "OptionsDialog.h"
#include "TransferDialog.h"
#include "optionsbuild.h"
#include "translator.h"

namespace
{
int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        std::fflush(stdout);
        failures++;
    }
}

static QList<QUrl> opened; // every URL help asked the browser to open
static bool browserFails = false;

static bool recordOpen(const QUrl &url)
{
    opened << url;
    return !browserFails;
}

// This function presses F1 in @p target and returns the URL help opened, or an empty URL if it opened none.
QUrl pressF1(QWidget *target)
{
    opened.clear();
    QKeyEvent press(QEvent::KeyPress, Qt::Key_F1, Qt::NoModifier);
    QApplication::sendEvent(target->focusWidget() ? target->focusWidget() : target, &press);
    expect(opened.size() <= 1, "one F1 opens help once");
    return opened.value(0);
}

QUrl pressF1(HTTraQt &app, int page)
{
    app.currentTab = page;
    return pressF1(&app);
}

// This function presses F1 in the modal dialog that @p open shows, then closes it, and returns the URL opened.
template <class Dialog> QUrl pressF1InModal(const std::function<void()> &open)
{
    QUrl url;
    QObject scope; // cancels the timer before url goes away
    QTimer::singleShot(0, &scope, [&url]() {
        if (Dialog *d = qobject_cast<Dialog *>(QApplication::activeModalWidget())) {
            d->activateWindow();
            QApplication::processEvents();
            url = pressF1(d);
            expect(d->isVisible(), "F1 leaves the dialog open");
            d->reject();
        }
    });
    open();
    return url;
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    app.urlOpener = recordOpen;
    app.show();
    app.activateWindow();
    QApplication::processEvents();
    expect(QApplication::activeWindow() == &app, "the main window is active");

    const QUrl start = pressF1(app, 0);
    expect(start.fileName() == "guide.html" && start.fragment() == "qt/step-start", "F1 on the start page");
    const QUrl project = pressF1(app, 1);
    expect(project.fileName() == "guide.html" && project.fragment() == "qt/step-project",
           "F1 on the project page");
    const QUrl done = pressF1(app, 5);
    expect(done.fileName() == "guide.html" && done.fragment() == "qt/step-done", "F1 on the end page");

    QDialog log(&app); // like the Log and Transfers windows
    log.show();
    log.activateWindow();
    QApplication::processEvents();
    expect(QApplication::activeWindow() == &log, "the modeless dialog is active");
    expect(pressF1(&log).isEmpty(), "F1 does nothing in a modeless dialog");
    log.hide();

    QDialog modal(&app);
    modal.setModal(true);
    modal.show();
    modal.activateWindow();
    QApplication::processEvents();
    expect(QApplication::activeWindow() == &modal, "the modal dialog is active");
    expect(pressF1(&modal).isEmpty(), "F1 does nothing while a modal dialog is open");
    modal.hide();

    // About opens the help contents, as in WinHTTrack. Add URL and the log window open their page's guide topic.
    const QUrl about = pressF1InModal<AboutDialog>([&app]() {
        QMetaObject::invokeMethod(&app, "about");
    });
    expect(about.fileName() == "index.html" && about.fragment().isEmpty(), "F1 in About");
    const QUrl addUrl = pressF1InModal<InsertUrlDialog>([&app]() {
        QMetaObject::invokeMethod(app.widgets[2], "onAddURL");
    });
    expect(addUrl.fileName() == "guide.html" && addUrl.fragment() == "qt/step-address", "F1 in Add URL");

    {
        OptionsDialog options(&app);
        optionsBuild *build = options.findChild<optionsBuild *>();
        const QUrl structure = pressF1InModal<BuildStringDialog>([build]() {
            QMetaObject::invokeMethod(build, "callBuildStringDialog");
        });
        expect(structure.fileName() == "guide.html" && structure.fragment() == "qt/opt-build", "F1 in the user-defined structure");
    }

    QAction *transfers = app.findChild<QAction *>("viewTransferAct");
    transfers->setEnabled(true); // as the progress page does
    app.StatsBuffer[0].strStatus = "receive";
    transfers->trigger();
    TransferDialog *transfer = app.findChild<TransferDialog *>();
    expect(transfer != nullptr, "the transfer window opens");

    if (transfer) {
        transfer->activateWindow();
        QApplication::processEvents();
        const QUrl run = pressF1(transfer);
        expect(run.fileName() == "guide.html" && run.fragment() == "qt/step-run", "F1 in the transfer window");
        delete transfer;
    }

    app.StatsBuffer[0].strStatus.clear();

    QTemporaryDir work;
    app.currentWorkDir = work.path();
    app.currentProject = "site";
    QDir().mkpath(app.currentProjectDir());
    QFile logFile(app.currentProjectDir() + "/hts-log.txt");
    expect(logFile.open(QIODevice::WriteOnly), "write the log");
    logFile.close();
    QMetaObject::invokeMethod(&app, "viewLog");
    LogDialog *logWindow = app.findChild<LogDialog *>();
    expect(logWindow != nullptr, "the log window opens");

    if (logWindow) {
        logWindow->activateWindow();
        QApplication::processEvents();
        const QUrl logHelp = pressF1(logWindow);
        expect(logHelp.fileName() == "guide.html" && logHelp.fragment() == "qt/step-done", "F1 in the log window");
        expect(logWindow->isVisible(), "F1 leaves the log window open");

        browserFails = true;
        QWidget *boxParent = nullptr;
        QTimer closer;
        QObject::connect(&closer, &QTimer::timeout, &closer, [&boxParent]() {
            if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                boxParent = box->parentWidget();
                box->reject();
            }
        });
        closer.start(0);
        pressF1(logWindow);
        closer.stop();
        browserFails = false;
        expect(boxParent == logWindow, "help that does not open says so over the log window");
        logWindow->close();
    }

    // As in WinHTTrack, one log window: View log again brings it forward, and another project's log replaces it.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QFile errFile(app.currentProjectDir() + "/hts-err.txt");
    expect(errFile.open(QIODevice::WriteOnly), "write the error log");
    errFile.close();
    QMetaObject::invokeMethod(&app, "viewLog");
    const QPointer<LogDialog> logDialog = app.findChild<LogDialog *>();
    expect(logDialog != nullptr && logDialog->windowTitle() == cTranslator::translate(_VIEW_LOG), "View log opens the log");
    QWidget front;
    front.show();
    front.activateWindow();

    if (logDialog) {
        logDialog->showMinimized();
    }

    QApplication::processEvents();
    QMetaObject::invokeMethod(&app, "viewErrorLog");
    QApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    expect(logDialog != nullptr && app.findChildren<LogDialog *>() == QList<LogDialog *> {logDialog} && QApplication::activeWindow() == logDialog
           && !logDialog->isMinimized(), "View error log brings the open log window forward");
    expect(logDialog != nullptr && logDialog->windowTitle() == cTranslator::translate(_VIEWERRLOG), "the open log window then shows the error log");
    front.hide();

    QTimer noLogCloser;
    QObject::connect(&noLogCloser, &QTimer::timeout, &noLogCloser, [] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            box->accept();
        }
    });
    noLogCloser.start(20);
    app.currentProject = "nolog";
    QMetaObject::invokeMethod(&app, "viewLog");
    noLogCloser.stop();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    expect(logDialog != nullptr && logDialog->isVisible(), "a project with no log leaves the open log window alone");

    QTemporaryDir otherWork; // the same project name in another folder is another project
    app.currentWorkDir = otherWork.path();
    app.currentProject = "site";
    QDir().mkpath(app.currentProjectDir());
    QFile otherLog(app.currentProjectDir() + "/hts-log.txt");
    expect(otherLog.open(QIODevice::WriteOnly), "write the other log");
    otherLog.close();
    QMetaObject::invokeMethod(&app, "viewLog");
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    const QList<LogDialog *> others = app.findChildren<LogDialog *>();
    expect(logDialog == nullptr && others.size() == 1, "another project's log replaces the open log window");

    for (LogDialog *window : others) {
        window->close();
    }

    std::printf("f1help: %s\n", failures ? "FAIL" : "all checks passed");
    std::fflush(nullptr);
    return failures != 0;
}
