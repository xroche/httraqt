// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef CMDQUOTE_H
#define CMDQUOTE_H

#include <QByteArrayList>
#include <QString>
#include <QStringList>
#include <QStringDecoder>
#include <httrack-library.h>

// Decode UTF-8 bytes from the engine, keeping a leading U+FEFF that QString::fromUtf8() drops.
inline QString exactUtf8(const char *bytes)
{
    QStringDecoder decoder(QStringDecoder::Utf8, QStringDecoder::Flag::ConvertInitialBom);
    return decoder(bytes);
}

// Returns @p value with TAB, CR and LF as spaces, as the engine's command line splitter reads them.
inline QString foldCommandSpaces(QString value)
{
    value.replace(QLatin1Char('\t'), QLatin1Char(' '));
    value.replace(QLatin1Char('\r'), QLatin1Char(' '));
    value.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return value;
}

// Quote one value for the engine command line, so that its spaces, quotes and
// backslashes come back as one argument. TAB, CR and LF become spaces.
inline QString quoteCommandArg(QString value)
{
    value = foldCommandSpaces(value);
    char *quoted = hts_quote_command_arg(value.toUtf8().constData());

    if (quoted != nullptr) {
        const QString result = exactUtf8(quoted);
        hts_free(quoted);
        return result;
    }
    // Out of memory still keeps the argument count.
    return QLatin1Char('"') + value + QLatin1Char('"');
}

// The UTF-8 words hts_main2() gets for @p args, after @p argv0, as a quoted command line gives them.
inline QByteArrayList commandArgv(const char *argv0, const QStringList &args)
{
    QByteArrayList argv{argv0};

    for (const QString &w : args) {
        argv << foldCommandSpaces(w).toUtf8();
    }

    return argv;
}

#endif
