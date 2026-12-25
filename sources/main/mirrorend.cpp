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


int mirrorEndTitleId(MirrorEnd end)
{
    // Only a mirror that reached its end says it finished.
    return end == MirrorEnd::Complete ? _MIRROR_FINISHED : mirrorEndTextId(end);
}
