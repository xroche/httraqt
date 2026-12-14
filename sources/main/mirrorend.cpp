// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "mirrorend.h"

MirrorEnd mirrorEnd(httrackp *opt, bool stopPressed)
{
#ifdef HTTRACK_VERSION_NUMBER
    (void) stopPressed;

    switch (hts_get_mirror_outcome(opt, NULL)) {
        case HTS_MIRROR_COMPLETE:
            return MirrorEnd::Complete;

        case HTS_MIRROR_CAPPED:
            return MirrorEnd::Capped;

        case HTS_MIRROR_INTERRUPTED:
            return MirrorEnd::Stopped;

        case HTS_MIRROR_ROLLED_BACK:
            return MirrorEnd::RolledBack;

        default: // an error, a run that never started, or a value from a newer engine
            return MirrorEnd::Failed;
    }

#else
    (void) opt;
    return stopPressed ? MirrorEnd::Stopped : MirrorEnd::Complete;
#endif
}
