// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef BROWSERLOGIN_H
#define BROWSERLOGIN_H

#include <QDialog>
#include <QList>
#include <QMap>
#include <QNetworkCookie>
#include <QUrl>
#include <functional>
#include "loginbundle.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QWebEnginePage;
class QWebEngineProfile;
class QWebEngineView;

/// Returns the folder under DATADIR that holds the browser profile of every project.
QString loginProfileRoot(const QString &dataDir);
/// Returns where the browser keeps the login of the project in PROJECTDIR, or "" without DATADIR or with ".." in PROJECTDIR.
QString loginProfileDir(const QString &dataDir, const QString &projectDir);
/// Cancels OWNER's login windows of the project in PROJECTDIR, deletes its browser profile, then its folder.
/// DONE, when set, gets whether the folder is gone. A folder that stays is deleted at the next start.
void forgetLoginProfile(QObject *owner, const QString &projectDir, const std::function<void(bool)> &done = {});
/// Deletes the profiles forgetLoginProfile could not, and those whose project folder has been gone for a day.
/// Call it at start, before any login window opens.
void sweepLoginProfiles();

/// Holds the cookies of one profile for every window that shares it, because the store reports each cookie once.
/// The store never reports the cookies it read back from the disk, so the jar keeps its own copy in FILE.
class LoginCookieJar : public QObject
{
        Q_OBJECT

    public:
        LoginCookieJar(QWebEngineProfile *profile, const QString &file);

        QMap<QString, QNetworkCookie> cookies;

    private:
        void save() const;

        QString file;
};

/// A browser window for logging in to a site.
/// Every window of one project and one parent shares a profile kept under the user's app data, so a second
/// login or a re-login finds the user still signed in. Without a project, the profile is off the record.
/// The window never blocks: the owner connects to finished(), then reads what the browser kept.
/// Only the Done button accepts, so closing the window cancels the login.
/// Go, or Enter in the address, opens the typed address.
/// Clear login emits cleared(), then forgets the project's profile, which cancels the window.
/// The Help button opens helpPage in the desktop browser.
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
        /// Tells the owner that the user cleared the login of the project in PROJECTDIR.
        void cleared(const QString &projectDir);

    private:
        void openAddress();
        /// Deletes the page and the view, then cancels the window, so the profile can go.
        void dropBrowser();

        friend void forgetLoginProfile(QObject *, const QString &, const std::function<void(bool)> &);

        QString project;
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
