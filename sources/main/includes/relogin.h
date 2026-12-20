// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef RELOGIN_H
#define RELOGIN_H

#include <QList>
#include <QMutex>
#include <QSet>
#include <QString>
#include <QUrl>
#include <functional>
#include <optional>

/// A login wall met mid-crawl, copied off the crawl thread for the GUI.
struct ReloginRequest {
    QString bundle; ///< the bundle covering the host
    QString login;  ///< the bundle's login line, or "" for none
    QUrl open;      ///< where the login browser opens
};

/// Should a challenge pause the crawl for a new login? Only a host with a bundle qualifies.
bool reloginWanted(bool hasBundle, bool hitsLogin, bool looksLikeLogin, bool bot);

/// Returns where the login browser opens: LOCATION resolved against URL, or URL itself for a bot challenge.
/// URL may lack a scheme, as the engine writes it, and then counts as http.
QUrl reloginOpenUrl(const QString &url, const QString &location, bool bot);

/// Returns the start address in URLS that names bundle NAME by its suffix, without that suffix, or "" when none does.
QString reloginStartAddress(const QString &urls, const QString &name);

/// The login walls of one crawl, between the crawl thread and the GUI thread. Thread-safe.
/// Each method that can resume the crawl sets the pause under the same lock post() takes.
class ReloginQueue
{
    public:
        /// SETPAUSE sets the engine's pause flag. It runs under the queue's lock.
        explicit ReloginQueue(std::function<void(bool)> setPause);

        /// Empties the queue and accepts login walls again, for a new crawl.
        void open();
        /// Crawl thread: queues REQUEST unless the queue is closed or its bundle already had its re-login.
        /// Returns true when queued, and the crawl must then pause.
        bool post(const ReloginRequest &request);
        /// Takes the next login wall. When none is left, resumes the crawl unless USERPAUSED.
        std::optional<ReloginRequest> next(bool userPaused);
        /// Is a login wall being handled?
        bool busy();
        /// Drops every login wall and refuses new ones, then resumes unless USERPAUSED. For a stop or the mirror's end.
        void close(bool userPaused);
        /// Applies the user's pause button, which never resumes past a login wall.
        void setUserPause(bool userPaused);

    private:
        QMutex mutex;
        std::function<void(bool)> setPause;
        QList<ReloginRequest> queue;
        QSet<QString> spent;  ///< bundles that had their one re-login in this crawl
        bool handling = false;
        bool closed = true;
};

#endif
