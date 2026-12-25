// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef BROWSERLOGIN_H
#define BROWSERLOGIN_H

#include <QDialog>
#include <QList>
#include <QNetworkCookie>
#include <QUrl>
#include "loginbundle.h"

class LoginCookieJar;
class QLabel;
class QLineEdit;
class QPushButton;
class QWebEnginePage;
class QWebEngineProfile;
class QWebEngineView;

/// Returns where the browser keeps the login of the project in PROJECTDIR: a folder of its own under DATADIR.
QString loginProfileDir(const QString &dataDir, const QString &projectDir);

/// A browser window for logging in to a site.
/// Every window of one project and one parent shares a profile kept under the user's app data, so a second
/// login or a re-login finds the user still signed in. Without a project, the profile is off the record.
/// The window never blocks: the owner connects to finished(), then reads what the browser kept.
/// Only the Done button accepts, so closing the window cancels the login.
/// Go, or Enter in the address, opens the typed address. Clear forgets every cookie of the project.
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

    private:
        void openAddress();

        QWebEngineProfile *profile;
        bool ownsProfile;
        QWebEnginePage *page;
        QWebEngineView *view;
        QLineEdit *address;
        QLabel *status;
        QPushButton *doneButton;
        LoginCookieJar *jar;
        QList<QUrl> visited;
};

#endif
