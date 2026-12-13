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

        /// The queue keeps at most this many lines and this many failed links, and a new one past it drops the oldest.
        static const int capacity = 2000;

        void addLine(int level, const char *msg);
        void addFailedLink(const char *adr, const char *fil, const char *msg);

        /// Moves everything queued since the last call into @p lines and @p links.
        /// @return how many lines and links the cap dropped since the last call.
        int take(QVector<Line> &lines, QVector<FailedLink> &links);
        void clear();

        /// Prefixes the text of @p line with its level name, as the log file does.
        static QString format(const Line &line);

    private:
        QMutex mutex;
        QVector<Line> lines;
        QVector<FailedLink> links;
        int dropped = 0;
};

#ifdef HTTRACK_VERSION_NUMBER
/// Chains the log and linkfailed hooks of @p opt into @p log, before hts_main2().
void installEngineLogHooks(httrackp *opt, EngineLog *log);
#endif

#endif
