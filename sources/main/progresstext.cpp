// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <httrack-library.h>
#include <htsopt.h>
#include "includes/progresstext.h"

QString elapsedTimeText(int seconds)
{
    if (seconds <= 0) {
        return QString::number(seconds);
    }

    char st[32];
    qsec2str_sized(st, sizeof(st), (TStamp) seconds);
    return QString::fromLatin1(st);
}

QString transferRateText(long current, long average)
{
    strc_int2bytes2 a, b;
    return QString::fromLatin1(int2bytessec(&a, current)) + " (" + QString::fromLatin1(int2bytessec(&b, average)) + ")";
}
