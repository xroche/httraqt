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

/// A browser window for logging in to a site. Its profile is off the record, so nothing reaches the disk.
/// The window never blocks: the owner connects to finished(), then reads what the browser kept.
/// Only the Done button accepts, so closing the window cancels the login.
/// The Help button opens helpPage in the desktop browser.
class BrowserLoginWindow : public QDialog
{
        Q_OBJECT

    public:
        BrowserLoginWindow(const QUrl &start, const QString &title, const QString &doneText,
                           const QString &tlsMessage, const QString &crashMessage, const QString &helpText,
                           const QUrl &helpPage, QWidget *parent);
        ~BrowserLoginWindow();

        /// Returns the page the browser is on.
        QUrl landedUrl() const;
        /// Returns the pages the browser went through, redirects included, followed by one page per cookie domain.
        QList<QUrl> hostUrls() const;
        /// Returns the cookies the browser holds.
        QList<QNetworkCookie> cookies() const {
            return jar.values();
        }
        /// Returns the User-Agent the browser sent.
        QString userAgent() const;
        /// Returns what the browser kept as a login to write for URL, still unnamed.
        LoginBundle login(const QString &url) const;

    private:
        QWebEngineProfile *profile;
        QWebEnginePage *page;
        QWebEngineView *view;
        QLineEdit *address;
        QLabel *status;
        QPushButton *doneButton;
        QMap<QString, QNetworkCookie> jar;
        QList<QUrl> visited;
};

#endif
