// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef CMDQUOTE_H
#define CMDQUOTE_H

#include <QString>
#include <httrack-library.h>

// Quote one value for the engine command line, so that its spaces, quotes and
// backslashes come back as one argument. TAB, CR and LF become spaces.
inline QString quoteCommandArg(QString value)
{
    value.replace(QLatin1Char('\t'), QLatin1Char(' '));
    value.replace(QLatin1Char('\r'), QLatin1Char(' '));
    value.replace(QLatin1Char('\n'), QLatin1Char(' '));
#ifdef HTTRACK_VERSION_NUMBER
    char *quoted = hts_quote_command_arg(value.toUtf8().constData());

    if (quoted != nullptr) {
        const QString result = QString::fromUtf8(quoted);
        hts_free(quoted);
        return result;
    }
#endif
    // httrack 3.52.0 has no escapes, and out of memory keeps the argument count.
    return QLatin1Char('"') + value + QLatin1Char('"');
}

#endif
