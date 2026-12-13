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

        /// The queue and the views keep the newest `capacity` lines and the newest `capacity` failed links.
        static constexpr int capacity = 2000;

        void addLine(int level, const char *msg);
        void addFailedLink(const char *adr, const char *fil, const char *msg);

        /// Takes everything queued since the last call.
        Batch take();

        /// Prefixes the text of @p line with the level name the log file uses.
        static QString format(const Line &line);

    private:
        QMutex mutex;
        Batch queued;
};

#ifdef HTTRACK_VERSION_NUMBER
/// Chains the log and linkfailed hooks of @p opt into @p log. Call it before hts_main2().
void installEngineLogHooks(httrackp *opt, EngineLog *log);
#endif

#endif
