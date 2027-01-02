// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <httrack-library.h>
#include <htsglobal.h>
#include <htsopt.h>

#include <QSysInfo>

#include "includes/engineinfo.h"
#include "version.h"
#include "versionlabel.h"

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

static const char newIssue[] = "https://github.com/xroche/httraqt/issues/new?template=";

// Encodes every reserved character, so GitHub never reads '+' as a space.
static QByteArray queryItem(const char *id, const QString &value)
{
    return '&' + QByteArray(id) + '=' + QUrl::toPercentEncoding(value);
}

QUrl bugReportUrl(const QString &crash)
{
    // Windows may cut a longer URL with no error, so crash is cut first to keep the whole URL under this.
    const qsizetype maxLength = 1999;
    QByteArray url = QByteArray(newIssue).append("bug.yml");

    url += queryItem("httraqt", QStringLiteral(HTTQTVERSION_LABEL));
    url += queryItem("httrack", engineVersionText(hts_version(), hts_is_available()));
    url += queryItem("os", QSysInfo::prettyProductName() + ", " + QSysInfo::currentCpuArchitecture());
    url += queryItem("qt", QString::fromLatin1(qVersion()));

    const QByteArray crashKey = "&crash=";
    QByteArray cut;

    for (qsizetype i = 0; i < crash.size();) {
        // Never split a surrogate pair.
        const qsizetype n = crash.at(i).isHighSurrogate() && i + 1 < crash.size() ? 2 : 1;
        const QByteArray encoded = QUrl::toPercentEncoding(crash.mid(i, n));

        if (encoded.size() > maxLength - url.size() - crashKey.size() - cut.size()) {
            break;
        }

        cut += encoded;
        i += n;
    }

    if (!cut.isEmpty()) {
        url += crashKey + cut;
    }

    return QUrl::fromEncoded(url, QUrl::StrictMode);
}

QUrl featureRequestUrl()
{
    return QUrl::fromEncoded(QByteArray(newIssue).append("feature.yml"), QUrl::StrictMode);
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
