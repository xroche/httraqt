// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// F1 opens the help page of the current wizard step, and does nothing in another window.

#include <cstdio>
#include <QApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QKeyEvent>
#include <QStandardPaths>
#include <QTextBrowser>
#include "httraqt.h"

namespace
{
int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// This function presses F1 in @p target and returns the URL handed to the browser.
QUrl pressF1(QWidget *target)
{
    QTextBrowser browser; // stands in for the browser, fresh each time because setSource(QUrl()) clears nothing

    for (const char *scheme : {"file", "https"}) {
        QDesktopServices::setUrlHandler(scheme, &browser, "setSource");
    }

    QKeyEvent press(QEvent::KeyPress, Qt::Key_F1, Qt::NoModifier);
    QApplication::sendEvent(target->focusWidget() ? target->focusWidget() : target, &press);

    for (const char *scheme : {"file", "https"}) {
        QDesktopServices::unsetUrlHandler(scheme);
    }

    return browser.source();
}

QUrl pressF1(HTTraQt &app, int page)
{
    app.currentTab = page;
    return pressF1(&app);
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    app.show();
    app.activateWindow();
    QApplication::processEvents();
    expect(QApplication::activeWindow() == &app, "the main window is active");

    const QUrl start = pressF1(app, 0);
    expect(start.fileName() == "guide.html" && start.fragment() == "win/step-start", "F1 on the start page");
    const QUrl project = pressF1(app, 1);
    expect(project.fileName() == "guide.html" && project.fragment() == "win/step-project",
           "F1 on the project page");
    const QUrl done = pressF1(app, 5);
    expect(done.fileName() == "guide.html" && done.fragment() == "win/step-done", "F1 on the end page");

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

    std::printf("f1help: %s\n", failures ? "FAIL" : "all checks passed");
    std::fflush(nullptr);
    return failures != 0;
}
