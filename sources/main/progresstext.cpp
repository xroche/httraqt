// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <httrack-library.h>
#include <htsopt.h>
#include "includes/progresstext.h"

QString byteCountText(qint64 bytes)
{
    strc_int2bytes2 text;
    return QString::fromLatin1(int2bytes(&text, (LLint) bytes));
}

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
    strc_int2bytes2 currentText, averageText;
    return QString::fromLatin1(int2bytessec(&currentText, current)) + " ("
           + QString::fromLatin1(int2bytessec(&averageText, average)) + ")";
}
