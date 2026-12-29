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
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include "httraqt.h"
#include "loginbackend.h"
#include "altletter.h"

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

struct LoginTestProbe {
    static QList<QNetworkCookie> cookies(HTTraQt *app, const QString &projectDir)
    {
        return app->loginHost->cookies(projectDir);
    }
};

/// Returns the first shown login window of APP, or the last one when NEWEST is set, or nullptr when none is shown.
inline QWidget *shownLogin(HTTraQt *app, bool newest = false)
{
    QWidget *found = nullptr;

    for (QWidget *w : app->findChildren<QWidget *>("BrowserLoginWindow")) {
        if (w->isVisible()) {
            found = w;

            if (!newest) {
                break;
            }
        }
    }

    return found;
}

/// Opens a login window on URL for APP's open project, and returns it, or nullptr when none opened.
inline QWidget *openLogin(HTTraQt *app, const QUrl &url)
{
    return app->openLoginWindow(url, [](const LoginSessionEnd &) {}) != 0 ? shownLogin(app, true) : nullptr;
}

/// Returns the browser profile login window W shows its page in, or nullptr.
inline QWebEngineProfile *loginWebProfile(QWidget *w)
{
    QWebEngineView *view = w != nullptr ? w->findChild<QWebEngineView *>() : nullptr;
    return view != nullptr && view->page() != nullptr ? view->page()->profile() : nullptr;
}

/// Clicks the first button of W labelled with APP's message TEXT. Returns false when W has none.
inline bool clickButton(HTTraQt *app, QWidget *w, int text)
{
    if (w == nullptr) {
        return false;
    }

    for (QPushButton *b : w->findChildren<QPushButton *>()) {
        if (noAlt(b->text()) == app->translate(text)) {
            b->click();
            return true;
        }
    }

    return false;
}

/// Does the login profile APP keeps for PROJECTDIR hold a cookie named NAME?
inline bool loginProfileHas(HTTraQt *app, const QString &projectDir, const QByteArray &name)
{
    for (const QNetworkCookie &c : LoginTestProbe::cookies(app, projectDir)) {
        if (c.name() == name) {
            return true;
        }
    }

    return false;
}

#endif
