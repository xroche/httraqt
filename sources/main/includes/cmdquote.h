// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef CMDQUOTE_H
#define CMDQUOTE_H

#include <QString>
#include <QStringDecoder>
#include <httrack-library.h>

// Decode UTF-8 bytes from the engine, keeping a leading U+FEFF that QString::fromUtf8() drops.
inline QString exactUtf8(const char *bytes)
{
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::ConvertInitialBom);
    return decoder(bytes);
}

// Quote one value for the engine command line, so that its spaces, quotes and
// backslashes come back as one argument. TAB, CR and LF become spaces.
inline QString quoteCommandArg(QString value)
{
    value.replace(QLatin1Char('\t'), QLatin1Char(' '));
    value.replace(QLatin1Char('\r'), QLatin1Char(' '));
    value.replace(QLatin1Char('\n'), QLatin1Char(' '));
    char *quoted = hts_quote_command_arg(value.toUtf8().constData());

    if (quoted != nullptr) {
        const QString result = exactUtf8(quoted);
        hts_free(quoted);
        return result;
    }
    // Out of memory still keeps the argument count.
    return QLatin1Char('"') + value + QLatin1Char('"');
}

#endif
