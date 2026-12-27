// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <httrack-library.h>
#include <htsopt.h>
#include "includes/progresstext.h"
#include "includes/translator.h"

QString byteCountText(qint64 bytes)
{
    strc_int2bytes2 text;
    return QString::fromLatin1(int2bytes(&text, static_cast<LLint>(bytes)));
}

QString elapsedTimeText(int seconds)
{
    if (seconds <= 0) {
        return QString::number(seconds);
    }

    char st[32];
    qsec2str_sized(st, sizeof(st), static_cast<TStamp>(seconds));
    return QString::fromLatin1(st);
}

QString transferRateText(long current, long average)
{
    strc_int2bytes2 currentText, averageText;
    return QString::fromLatin1(int2bytessec(&currentText, current)) + " ("
           + QString::fromLatin1(int2bytessec(&averageText, average)) + ")";
}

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
