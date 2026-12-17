// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef BROWSERLOGIN_H
#define BROWSERLOGIN_H

#include <QDialog>
#include <QList>
#include <QMap>
#include <QNetworkCookie>
#include <QUrl>

class QLabel;
class QLockFile;
class QLineEdit;
class QPushButton;
class QWebEnginePage;
class QWebEngineProfile;
class QWebEngineView;

/// Removes the profile folders that earlier runs left, when no running process owns them.
void sweepLoginProfiles();

/// A browser window for logging in to a site, with a private profile that is deleted on close.
/// It never blocks: the owner connects to finished(), then reads what the browser kept.
class BrowserLoginWindow : public QDialog
{
        Q_OBJECT

    public:
        BrowserLoginWindow(const QUrl &start, const QString &title, const QString &doneText, QWidget *parent);
        ~BrowserLoginWindow();

        /// The page the browser is on.
        QUrl landedUrl() const;
        /// Every page the browser went through, redirects included, in order.
        QList<QUrl> visitedUrls() const {
            return visited;
        }
        /// The pages above, then one per cookie domain.
        QList<QUrl> hostUrls() const;
        QList<QNetworkCookie> cookies() const {
            return jar.values();
        }
        /// The User-Agent the browser sent.
        QString userAgent() const;
        /// Texts for a refused certificate and for a dead browser, set by the owner.
        QString tlsMessage;
        QString crashMessage;
        /// Did the browser process die?
        bool crashed() const {
            return browserDied;
        }

    private slots:
        void onUrlChanged(const QUrl &url);
        void onCertificateError(const QString &text);
        void onCrashed();
        void finishSoon();

    private:
        QString profileDir;
        QLockFile *lockFile;
        QWebEngineProfile *profile;
        QWebEnginePage *page;
        QWebEngineView *view;
        QLineEdit *address;
        QLabel *status;
        QPushButton *done;
        QMap<QString, QNetworkCookie> jar;
        QList<QUrl> visited;
        bool browserDied;
};

#endif
