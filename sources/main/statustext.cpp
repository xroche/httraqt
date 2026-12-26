// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/statustext.h"
#include "includes/translator.h"

QString statusText(bool stopping, bool paused, bool blinkOn, bool parsing, int phase, const QString &shown)
{
    // A stopping mirror ends at once, so there is nothing left to press.
    if (stopping) {
        return QString();
    }

    if (paused) {
        return blinkOn ? cTranslator::translate(_PAUSED) : QString();
    }

    if (!parsing) {
        return cTranslator::translate(_RECFILES);
    }

    static constexpr int phases[] = {_PARSHTML, _TESTINGLINKS, _PURG, _LCACHE, _WAITTIME, _TRDATA};

    if (phase < 0 || phase >= static_cast<int>(sizeof(phases) / sizeof(phases[0]))) {
        return shown;
    }

    return cTranslator::translate(phases[phase]);
}
