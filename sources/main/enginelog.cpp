// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/enginelog.h"

#include <QMutexLocker>

#include <htsdefines.h>
#include <htsopt.h>

template <typename T> static void push(QVector<T> &queue, T &&item, int &dropped)
{
    if (queue.size() >= EngineLog::capacity) {
        queue.removeFirst();
        dropped++;
    }

    queue.append(std::move(item));
}

void EngineLog::addLine(int level, const char *msg)
{
    Line line{level, QString::fromUtf8(msg != NULL ? msg : "")};
    QMutexLocker lock(&mutex);
    push(lines, std::move(line), dropped);
}

void EngineLog::addFailedLink(const char *adr, const char *fil, const char *msg)
{
    FailedLink link{QString::fromUtf8(adr != NULL ? adr : "") + QString::fromUtf8(fil != NULL ? fil : ""),
                    QString::fromUtf8(msg != NULL ? msg : "")};
    QMutexLocker lock(&mutex);
    push(links, std::move(link), dropped);
}

int EngineLog::take(QVector<Line> &outLines, QVector<FailedLink> &outLinks)
{
    QMutexLocker lock(&mutex);
    outLines.swap(lines);
    outLinks.swap(links);
    lines.clear();
    links.clear();
    const int n = dropped;
    dropped = 0;
    return n;
}

void EngineLog::clear()
{
    QVector<Line> l;
    QVector<FailedLink> k;
    (void) take(l, k);
}

QString EngineLog::format(const Line &line)
{
    static const char *const names[] = {"Panic", "Error", "Warning", "Notice", "Info", "Debug", "Trace"};
    const int n = sizeof(names) / sizeof(names[0]);
    const char *name = line.level >= 0 && line.level < n ? names[line.level] : "Log";
    return QString::fromLatin1(name) + ": " + line.text;
}

#ifdef HTTRACK_VERSION_NUMBER
static void __cdecl onLog(t_hts_callbackarg *carg, httrackp *, int level, const char *msg)
{
    static_cast<EngineLog *>(CALLBACKARG_USERDEF(carg))->addLine(level, msg);
}

static void __cdecl onLinkFailed(t_hts_callbackarg *carg, httrackp *, const char *adr, const char *fil, int,
                                 const char *msg)
{
    static_cast<EngineLog *>(CALLBACKARG_USERDEF(carg))->addFailedLink(adr, fil, msg);
}

void installEngineLogHooks(httrackp *opt, EngineLog *log)
{
    CHAIN_FUNCTION(opt, log, onLog, log);
    CHAIN_FUNCTION(opt, linkfailed, onLinkFailed, log);
}
#endif
