// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/enginelog.h"

#include <climits>
#include <cstring>
#include <string>
#include <utility>
#include <QMutexLocker>

#include <htsdefines.h>
#include <htsopt.h>

template <typename T> static void push(QVector<T> &queue, T &&item)
{
    if (queue.size() >= EngineLog::capacity) {
        queue.removeFirst();
    }

    queue.append(std::move(item));
}

void EngineLog::addLine(int level, const char *msg)
{
    Line line{level, QString::fromUtf8(msg)};
    QMutexLocker lock(&mutex);
    push(queued.lines, std::move(line));
}

void EngineLog::addFailedLink(const char *adr, const char *fil, const char *msg)
{
    FailedLink link{QString::fromUtf8(adr) + QString::fromUtf8(fil), QString::fromUtf8(msg)};
    QMutexLocker lock(&mutex);

    if (summary.count < INT_MAX) {
        summary.count++;
    }

    if (summary.first.size() < failedShown) {
        summary.first.append(link);
    }

    push(queued.failed, std::move(link));
}

EngineLog::FailedSummary EngineLog::failedSummary()
{
    QMutexLocker lock(&mutex);
    return summary;
}

void EngineLog::resetFailedSummary()
{
    QMutexLocker lock(&mutex);
    summary = FailedSummary();
}

EngineLog::Batch EngineLog::take()
{
    QMutexLocker lock(&mutex);
    return std::exchange(queued, Batch());
}

QString EngineLog::format(const Line &line)
{
    // The table follows hts_log_type, and the log file writes a notice as "Info".
    static const char *const names[] = {"Panic", "Error", "Warning", "Info", "Info", "Debug", "Trace"};
    const unsigned n = sizeof(names) / sizeof(names[0]);
    const char *name = static_cast<unsigned>(line.level) < n ? names[line.level] : "Log";
    return QString::fromLatin1(name) + ": " + line.text;
}

// The engine masks secrets in log lines, but not in the path and reason it gives this hook.
static std::string hidden(httrackp *opt, const char *s)
{
    std::string buf(s);
    buf.resize(buf.size() * 2 + 4);
    hts_hide_secrets(opt, &buf[0], buf.size());
    buf.resize(std::strlen(buf.c_str()));
    return buf;
}

static void __cdecl onLog(t_hts_callbackarg *carg, httrackp *, int level, const char *msg)
{
    static_cast<EngineLog *>(CALLBACKARG_USERDEF(carg))->addLine(level, msg);
}

static void __cdecl onLinkFailed(t_hts_callbackarg *carg, httrackp *opt, const char *adr, const char *fil, int,
                                 const char *msg)
{
    // A transfer cut by a stop or an abort is not a network failure.
    if (hts_stop_requested(opt)) {
        return;
    }

    static_cast<EngineLog *>(CALLBACKARG_USERDEF(carg))->addFailedLink(adr, hidden(opt, fil).c_str(),
                                                                         hidden(opt, msg).c_str());
}

void installEngineLogHooks(httrackp *opt, EngineLog *log)
{
    CHAIN_FUNCTION(opt, log, onLog, log);
    CHAIN_FUNCTION(opt, linkfailed, onLinkFailed, log);
}
