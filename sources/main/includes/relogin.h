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

class QObject;
class QTimer;

/// A login wall met mid-crawl, copied off the crawl thread for the GUI.
struct ReloginRequest {
    QString bundle; ///< the bundle covering the host
    QString login;  ///< the bundle's login line, or "" for none
    QUrl open;      ///< where the login browser opens
    QString start;  ///< the start address that names the bundle, without its suffix, or "" for none
};

/// Should a challenge pause the crawl for a new login? It needs a bundle with its start address, and an http(s) target.
bool reloginWanted(const char *bundle, const char *bundleUrl, bool hitsLogin, bool looksLikeLogin, bool bot,
                   const char *target);

/// How a wait for the engine's bundle reload ended.
enum class ReloadEnd { Loaded, Failed, TimedOut };

/// How long the crawl waits for a re-login's reload, as in WinHTTrack.
constexpr int reloginReloadWaitMs = 30000;

/// Polls STATUS every 100 ms until it counts more reloads than BEFORE, or LIMITMS pass. Then stops, and calls DONE
/// once with how the wait ended and the engine's error. STATUS sets the reload count and error, and returns whether
/// the last reload loaded. Returns the polling timer, a child of PARENT: stop it to give up without a call.
QTimer *waitForReload(QObject *parent, unsigned int before,
                      const std::function<bool(unsigned int *done, QString *why)> &status,
                      const std::function<void(ReloadEnd end, const QString &why)> &done,
                      int limitMs = reloginReloadWaitMs);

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
        /// Returns true when queued, after pausing the crawl.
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
