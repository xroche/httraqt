// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "mirrorend.h"
#include "translator.h"

#include <tuple>

MirrorEnd readMirrorEnd(httrackp *opt)
{
    switch (hts_get_mirror_outcome(opt, nullptr)) {
        case HTS_MIRROR_COMPLETE:
            return MirrorEnd::Complete;

        case HTS_MIRROR_CAPPED:
            return MirrorEnd::Capped;

        case HTS_MIRROR_INTERRUPTED:
            return MirrorEnd::Stopped;

        case HTS_MIRROR_ROLLED_BACK:
            return MirrorEnd::RolledBack;

        default: // also a run that never started, and values from a newer engine
            return MirrorEnd::Failed;
    }

}


QString readMirrorError(httrackp *opt)
{
    return opt != nullptr ? QString::fromUtf8(hts_errmsg(opt)).trimmed() : QString();
}


QString readMirrorReason(httrackp *opt)
{
    const char *reason = nullptr;
    std::ignore = hts_get_mirror_outcome(opt, &reason); // readMirrorEnd() reads the outcome
    return QString::fromUtf8(reason);
}


QString mirrorReasonText(const QString &reason)
{
    static const struct {
        const char *name;
        int id;
        const char *file;
    } texts[] = {
        {"dns", _REASON_DNS, ""},
        {"connect", _REASON_CONNECT, ""},
        {"proxy", _REASON_PROXY, ""},
        {"stopped", _REASON_STOPPED, ""},
        {"max_size", _REASON_MAX_SIZE, ""},
        {"max_time", _REASON_MAX_TIME, ""},
        {"max_links", _REASON_MAX_LINKS, ""},
        {"warc_lost", _REASON_WARC_LOST, ""},
        {"aborted", _REASON_ABORTED, ""},
        {"changes_write", _REASON_WRITE, "hts-changes.json"},
        {"manifest_write", _REASON_WRITE, "hts-manifest.jsonl"},
        {"events_write", _REASON_WRITE, "hts-events.jsonl"},
        {"index_write", _REASON_WRITE, "hts-cache/new.lst"},
        {"cache_write", _REASON_CACHE_WRITE, ""},
        {"run_write", _REASON_WRITE, "hts-run.json"},
    };

    for (const auto &entry : texts) {
        if (reason == QLatin1String(entry.name)) {
            return QString(cTranslator::translate(entry.id)).replace("%s", entry.file);
        }
    }

    return QString();
}


int mirrorEndTextId(MirrorEnd end)
{
    switch (end) {
        case MirrorEnd::Complete:
#ifdef Q_OS_WIN
            return _F22;
#else
            // This text omits "Click Exit", because the button says Quit here.
            return _F22_QUIT;
#endif

        case MirrorEnd::Capped:
            return _MIRROR_CAPPED;

        case MirrorEnd::Stopped:
            return _MIRROR_STOPPED;

        case MirrorEnd::RolledBack:
            return _MIRROR_ROLLED_BACK;

        case MirrorEnd::Failed:
            break;
    }

    return _MIRROR_FAILED;
}


bool mirrorEndResumable(MirrorEnd end)
{
    // A capped or rolled-back mirror needs an update, because a continue would stop at the same limit or trust the restored cache.
    return end == MirrorEnd::Stopped;
}


int mirrorEndTitleId(MirrorEnd end)
{
    // Only a mirror that reached its end says it finished.
    return end == MirrorEnd::Complete ? _MIRROR_FINISHED : mirrorEndTextId(end);
}
