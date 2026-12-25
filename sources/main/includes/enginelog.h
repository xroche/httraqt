// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ENGINELOG_H
#define ENGINELOG_H

#include <QMutex>
#include <QString>
#include <QVector>

#include <httrack-library.h>

/// Collects the engine's log lines and failed links from any engine thread, for the GUI thread to take.
class EngineLog
{
    public:
        struct Line {
            int level; ///< an hts_log_type
            QString text;
        };
        struct FailedLink {
            QString url;
            QString reason;
        };
        struct Batch {
            QVector<Line> lines;
            QVector<FailedLink> failed;
        };
        struct FailedSummary {
            int count = 0; ///< every failed link, up to INT_MAX
            QVector<FailedLink> first; ///< the first `failedShown` of them
        };

        /// The end page lists this many failed links, as WinHTTrack does.
        static constexpr int failedShown = 5;

        /// The queue and the views keep the newest `capacity` lines and the newest `capacity` failed links.
        static constexpr int capacity = 2000;

        void addLine(int level, const char *msg);
        void addFailedLink(const char *adr, const char *fil, const char *msg);

        /// Takes everything queued since the last call.
        Batch take();

        /// Returns the failed links counted since the last resetFailedSummary(), which take() does not reset.
        FailedSummary failedSummary();
        /// Starts a new count of failed links. Call it before each mirror.
        void resetFailedSummary();

        /// Prefixes the text of @p line with the level name the log file uses.
        static QString format(const Line &line);

    private:
        QMutex mutex;
        Batch queued;
        FailedSummary summary;
};

/// Chains the log and linkfailed hooks of @p opt into @p log. Call it before hts_main2().
void installEngineLogHooks(httrackp *opt, EngineLog *log);

#endif
