// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LOGINBUNDLE_H
#define LOGINBUNDLE_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

class QNetworkCookie;

/// Returns URL without userinfo, fragment and secret-looking query values, as the address box is saved in clear.
QString loginSafeUrl(const QUrl &url);

/// Returns the http and https hosts of URLS, each once, as a comma-separated list under MAXBYTES bytes.
QString loginHostList(const QList<QUrl> &urls, int maxBytes);

/// Returns COOKIES as a Netscape cookies.txt for the engine, and counts in *SKIPPED those it cannot carry.
QString loginCookiesText(const QList<QNetworkCookie> &cookies, int *skipped);

/// What the engine says about a login bundle.
struct LoginBundleResult {
    bool ok = false;
    QString name;
    QString url;    ///< the start URL to use, ending with the bundle suffix
    QString agent;
    QString error;
    int cookies = 0;
    int dropped = 0;
};

/// The login a user did in the browser window, kept until the project is saved.
struct LoginBundle {
    QString name;   ///< the bundle name, from the dry run
    QString paste;
    QString agent;
    QString url;
    QString hosts;

    bool isEmpty() const {
        return url.isEmpty();
    }
};

#ifdef HTTRAQT_HAVE_BUNDLES
/// Asks the engine to name and check BUNDLE. FOLDER is where it writes, and is not needed for a dry run.
/// Needs hts_init() to have run.
LoginBundleResult loginBundleRun(const LoginBundle &bundle, const QString &folder, bool dryRun);
#endif

#endif
