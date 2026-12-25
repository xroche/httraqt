// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <httrack-library.h>
#include <htsglobal.h>
#include <htsopt.h>

#include "includes/engineinfo.h"

QString engineVersionText(const char *version, const char *features)
{
    QString text = QString::fromUtf8(version);

    if (features != nullptr && *features != '\0') {
        text += " (" + QString::fromUtf8(features) + ")";
    }

    return text;
}

QUrl updateUrl(const QString &language)
{
    // The server reads 0 as Windows and any other number as a source release.
#ifdef Q_OS_WIN
    const int platform = 0;
#else
    const int platform = 1;
#endif

    return QUrl(QString::asprintf(HTS_UPDATE_WEBSITE, platform, language.toUtf8().constData()));
}

const httrackp *engineDefaults()
{
    static const httrackp *const defaults = (hts_init(), hts_create_opt());

    return defaults;
}


bool startEngineNetwork()
{
#ifdef _WIN32
    // libhttrack leaves Winsock to its caller, and one start serves every mirror.
    static const bool started = hts_winsock_start() != HTS_FALSE;
    return started;
#else
    return true;
#endif
}
