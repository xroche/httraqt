// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Shared test checks: expect() counts failures, and main() returns exitCode().
#ifndef HTTRAQT_TESTS_CHECK_H
#define HTTRAQT_TESTS_CHECK_H

#include <cstdio>
#include <cstdlib>

inline int failures = 0;

// Prints the failed check and counts it. HTTRAQT_CHECK_FAIL fails the first call, to prove main() returns the count.
inline void expect(bool ok, const char *what)
{
    static bool injected = false;
    if (!injected) {
        injected = true;
        if (std::getenv("HTTRAQT_CHECK_FAIL")) {
            std::printf("FAIL: forced by HTTRAQT_CHECK_FAIL\n");
            failures++;
        }
    }
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        // A crash after the check would drop a buffered line.
        std::fflush(stdout);
        failures++;
    }
}

// What should main() return? 0 when every check passed, 1 otherwise.
inline int exitCode()
{
    return failures == 0 ? 0 : 1;
}

#ifdef QT_CORE_LIB
#include <QCoreApplication>
#include <QElapsedTimer>
#include <functional>

// Runs the event loop until DONE holds or MS pass. Returns DONE.
inline bool waitFor(const std::function<bool()> &done, int ms = 3000)
{
    QElapsedTimer clock;
    clock.start();

    while (!done() && clock.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }

    return done();
}
#endif

#if defined(QT_CORE_LIB) && defined(QT_WIDGETS_LIB) // QT_WIDGETS_LIB alone reaches the WebKit tests, which do not link Qt
#include <QKeyEvent>
#include <QPlainTextEdit>

// Does Shift+End select text in @p view? It does when the view has a keyboard caret, which shows its focus.
inline bool keyboardSelects(QPlainTextEdit *view)
{
    view->moveCursor(QTextCursor::Start);
    QKeyEvent press(QEvent::KeyPress, Qt::Key_End, Qt::ShiftModifier);
    QCoreApplication::sendEvent(view, &press);
    const bool selects = view->textCursor().hasSelection();
    view->moveCursor(QTextCursor::Start);
    return selects;
}
#endif

#endif
