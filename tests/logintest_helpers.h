// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Helpers shared by the browser login tests.
#ifndef HTTRAQT_TESTS_LOGINTEST_HELPERS_H
#define HTTRAQT_TESTS_LOGINTEST_HELPERS_H

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QEventLoop>
#include <QFile>
#include <QNetworkCookie>
#include <QPushButton>
#include "browserlogin.h"
#include "httraqt.h"

/// Runs the event loop until DONE holds or MS milliseconds pass, then returns DONE.
template <typename F> inline bool waitFor(F done, int ms = 30000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
    }

    return done();
}

/// Returns the bytes of the file at PATH, or an empty array when it cannot be read.
inline QByteArray fileText(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

/// Returns the first shown login window of APP, or the last one when NEWEST is set, or nullptr when none is shown.
inline BrowserLoginWindow *shownLogin(HTTraQt *app, bool newest = false)
{
    BrowserLoginWindow *found = nullptr;

    for (BrowserLoginWindow *w : app->findChildren<BrowserLoginWindow *>()) {
        if (w->isVisible()) {
            found = w;

            if (!newest) {
                break;
            }
        }
    }

    return found;
}

/// Clicks the first button of W labelled with APP's message TEXT. Returns false when W has none.
inline bool clickButton(HTTraQt *app, BrowserLoginWindow *w, int text)
{
    for (QPushButton *b : w->findChildren<QPushButton *>()) {
        if (b->text() == app->translate(text)) {
            b->click();
            return true;
        }
    }

    return false;
}

/// Does the login profile OWNER keeps for PROJECTDIR hold a cookie named NAME?
inline bool loginProfileHas(QObject *owner, const QString &projectDir, const QByteArray &name)
{
    for (const QNetworkCookie &c : loginProfileCookies(owner, projectDir)) {
        if (c.name() == name) {
            return true;
        }
    }

    return false;
}

#endif
