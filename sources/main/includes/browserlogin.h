// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef BROWSERLOGIN_H
#define BROWSERLOGIN_H

#include <QDialog>
#include <QList>
#include <QMap>
#include <QNetworkCookie>
#include <QUrl>
#include "loginbundle.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QWebEnginePage;
class QWebEngineProfile;
class QWebEngineView;

/// Returns the login profile OWNER keeps for the project in PROJECTDIR this run, or null when it has none.
QWebEngineProfile *findLoginProfile(QObject *owner, const QString &projectDir);
/// Returns the cookies of the project in PROJECTDIR that OWNER's login profiles hold.
QList<QNetworkCookie> loginProfileCookies(QObject *owner, const QString &projectDir);
/// Cancels OWNER's login windows of the project in PROJECTDIR, deletes their pages, then its profile.
void forgetLoginProfile(QObject *owner, const QString &projectDir);

/// Holds the cookies of one profile for every window that shares it, because the store reports each cookie once.
class LoginCookieJar : public QObject
{
        Q_OBJECT

    public:
        explicit LoginCookieJar(QWebEngineProfile *profile);

        QMap<QString, QNetworkCookie> cookies;
};

/// A browser window for logging in to a site.
/// Every window of one project and one parent shares an off-the-record profile until the parent goes, so a second
/// login or a re-login in one run finds the user still signed in. The browser writes no login to disk.
/// Clear login gives its window a new empty profile, which later windows share, and the other windows keep the old one.
/// The window never blocks: the owner connects to finished(), then reads what the browser kept.
/// Only the Done button accepts, so closing the window cancels the login.
/// Go, or Enter in the address, opens the typed address.
/// Clear login reloads the page signed out, and changes nothing else of the project.
/// The Help button emits helpRequested(helpPage).
class BrowserLoginWindow : public QDialog
{
        Q_OBJECT

    public:
        BrowserLoginWindow(const QUrl &start, const QString &title, const QString &doneText,
                           const QString &tlsMessage, const QString &crashMessage, const QString &helpText,
                           const QUrl &helpPage, const QString &goText, const QString &clearText,
                           const QString &projectDir, QWidget *parent);
        ~BrowserLoginWindow();

        /// Returns the page the browser is on.
        QUrl landedUrl() const;
        /// Returns the pages the browser went through, redirects included, followed by one page per cookie domain.
        QList<QUrl> hostUrls() const;
        /// Returns the cookies the browser holds, those of earlier windows of the project included.
        QList<QNetworkCookie> cookies() const;
        /// Returns the User-Agent the browser sent.
        QString userAgent() const;
        /// Returns what the browser kept as a login to write for URL, still unnamed.
        LoginBundle login(const QString &url) const;

    signals:
        /// Asks the owner to open the help page @p url.
        void helpRequested(const QUrl &url);

    private:
        void openAddress();
        /// Makes the page and the view in the project's profile, or in a private one, and opens URL.
        void buildBrowser(const QUrl &url);
        /// Deletes the view, the page and an owned profile, then forgets them.
        void releaseBrowser();
        /// Deletes the page and the view, then cancels the window, so the profile can go.
        void dropBrowser();
        /// Does a login window of P's owner still use P?
        static bool profileInUse(QWebEngineProfile *p);
        /// Returns OWNER's login windows of the project in PROJECTDIR, whatever their profile.
        static QList<BrowserLoginWindow *> projectWindows(QObject *owner, const QString &projectDir);

        friend void forgetLoginProfile(QObject *, const QString &);
        friend QList<QNetworkCookie> loginProfileCookies(QObject *, const QString &);

        QString project;
        QString tlsMessage;
        QString crashMessage;
        QWebEngineProfile *profile;
        bool ownsProfile;
        QWebEnginePage *page;
        QWebEngineView *view;
        QLineEdit *address;
        QLabel *status;
        QPushButton *goButton;
        QPushButton *clearButton;
        QPushButton *doneButton;
        LoginCookieJar *jar;
        QList<QUrl> visited;
};

#endif
