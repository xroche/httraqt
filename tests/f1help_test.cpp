// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// F1 opens the help page of the current wizard step, or the help index when the step has none.

#include <cstdio>
#include <QApplication>
#include <QDesktopServices>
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

// Presses F1 on page @p page and returns the URL handed to the browser.
QUrl pressF1(HTTraQt &app, QTextBrowser &browser, int page)
{
    browser.setSource(QUrl());
    app.currentTab = page;
    QKeyEvent press(QEvent::KeyPress, Qt::Key_F1, Qt::NoModifier);
    QApplication::sendEvent(app.focusWidget() ? app.focusWidget() : &app, &press);
    return browser.source();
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

    // Stands in for the browser, so the test sees what F1 opens.
    QTextBrowser browser;

    for (const char *scheme : {"file", "http", "https"}) {
        QDesktopServices::setUrlHandler(scheme, &browser, "setSource");
    }

    const QUrl start = pressF1(app, browser, 0);
    expect(start.fileName() == "guide.html" && start.fragment() == "win/step-start", "F1 on the start page");
    const QUrl project = pressF1(app, browser, 1);
    expect(project.fileName() == "guide.html" && project.fragment() == "win/step-project",
           "F1 on the project page");
    const QUrl done = pressF1(app, browser, 5);
    expect(done.fileName() == "guide.html" && done.fragment() == "win/step-done", "F1 on the end page");
    const QUrl other = pressF1(app, browser, -1);
    expect(other.fileName() == "index.html" && other.fragment().isEmpty(), "F1 off the wizard opens the index");

    std::printf("f1help: %s\n", failures ? "FAIL" : "all checks passed");
    std::fflush(nullptr);
    return failures != 0;
}
