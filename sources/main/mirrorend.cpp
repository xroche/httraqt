// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "mirrorend.h"
#include "translator.h"

MirrorEnd readMirrorEnd(httrackp *opt)
{
    switch (hts_get_mirror_outcome(opt, NULL)) {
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
    return opt != NULL ? QString::fromUtf8(hts_errmsg(opt)).trimmed() : QString();
}


QString readMirrorReason(httrackp *opt)
{
    const char *reason = NULL;
    const hts_mirror_outcome outcome = hts_get_mirror_outcome(opt, &reason);

    if ((outcome != HTS_MIRROR_ROLLED_BACK && outcome != HTS_MIRROR_ERROR) || reason == NULL) {
        return QString();
    }

    return QString::fromUtf8(reason);
}


MirrorReasonText mirrorReasonText(const QString &reason)
{
    static const struct {
        const char *name;
        MirrorReasonText text;
    } texts[] = {
        {"dns", {_REASON_DNS, NULL}},
        {"connect", {_REASON_CONNECT, NULL}},
        {"proxy", {_REASON_PROXY, NULL}},
        {"stopped", {_REASON_STOPPED, NULL}},
        {"max_size", {_REASON_MAX_SIZE, NULL}},
        {"max_time", {_REASON_MAX_TIME, NULL}},
        {"max_links", {_REASON_MAX_LINKS, NULL}},
        {"warc_lost", {_REASON_WARC_LOST, NULL}},
        {"aborted", {_REASON_ABORTED, NULL}},
        {"changes_write", {_REASON_WRITE, "hts-changes.json"}},
        {"manifest_write", {_REASON_WRITE, "hts-manifest.jsonl"}},
        {"events_write", {_REASON_WRITE, "hts-events.jsonl"}},
        {"index_write", {_REASON_WRITE, "hts-cache/new.lst"}},
        {"cache_write", {_REASON_WRITE, "hts-cache/new.zip"}},
        {"run_write", {_REASON_WRITE, "hts-run.json"}},
    };

    for (const auto &entry : texts) {
        if (reason == QLatin1String(entry.name)) {
            return entry.text;
        }
    }

    return {-1, NULL};
}


int mirrorEndTextId(MirrorEnd end)
{
    switch (end) {
        case MirrorEnd::Complete:
            return _F22;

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
