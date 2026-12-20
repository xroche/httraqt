// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef RELOGIN_H
#define RELOGIN_H

#include <QMutex>
#include <QSet>
#include <QString>
#include <QUrl>

/// A login wall met mid-crawl, copied off the crawl thread for the GUI.
struct ReloginRequest {
    QString bundle; ///< the bundle covering the host
    QString login;  ///< the bundle's login line, or "" for none
    QUrl open;      ///< where the login browser opens
};

/// Should a challenge pause the crawl for a new login?
/// Only a host covered by a bundle qualifies, on a hit of its login page, a guessed login page, or a bot challenge.
bool reloginWanted(bool hasBundle, bool hitsLogin, bool looksLikeLogin, bool bot);

/// Returns where the login browser opens: LOCATION resolved against URL, or URL itself for a bot challenge.
/// URL may lack a scheme, as the engine writes it, and then counts as http.
QUrl reloginOpenUrl(const QString &url, const QString &location, bool bot);

/// Returns the start address in URLS that names bundle NAME by its suffix, without that suffix, or "" when none does.
QString reloginStartAddress(const QString &urls, const QString &name);

/// Allows one re-login per bundle per crawl. Thread-safe.
class ReloginGate
{
    public:
        /// Forgets the bundles already spent, for a new crawl.
        void reset();
        /// Returns true the first time NAME asks in this crawl, false after.
        bool claim(const QString &name);

    private:
        QMutex mutex;
        QSet<QString> spent;
};

#endif
