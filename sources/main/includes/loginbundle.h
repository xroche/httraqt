// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LOGINBUNDLE_H
#define LOGINBUNDLE_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

class QNetworkCookie;

/// The caps of the engine's cookies.txt reader: domain and path bytes, and name plus value bytes.
constexpr int loginMaxDomain = 255;
constexpr int loginMaxPath = 255;
constexpr int loginMaxNameValue = 4096;
/// The byte budget of the host list, which the engine stores in 1024 bytes.
constexpr int loginMaxHosts = 1000;

/// Is URL an http or https address with a host?
bool isWebUrl(const QUrl &url);

/// Returns the address a login starts from: LANDED when it is a web address, else START.
QUrl pickLanded(const QUrl &landed, const QUrl &start);

/// Returns URL as scheme, host, port and path only, because the address box is saved in clear.
/// It drops userinfo, query, fragment and `;param` segments, and returns "" for a non-web address.
/// A token inside a path segment, such as /reset/TOKEN, still passes.
/// It mirrors WinHTTrack's browserLoginSafeUrl.
QString loginSafeUrl(const QUrl &url);

/// Returns the http and https hosts of URLS, each once, as a comma-separated list under MAXBYTES bytes.
QString loginHostList(const QList<QUrl> &urls, int maxBytes);

/// Returns COOKIES as a Netscape cookies.txt for the engine, without the ones it cannot carry.
QString loginCookiesText(const QList<QNetworkCookie> &cookies);

/// What the engine says about a login bundle.
struct LoginBundleResult {
    bool ok = false;
    QString name;
    QString url;    ///< the start URL to use, ending with the bundle suffix
    QString error;
};

/// The login a user did in the browser window, kept until the project is launched or saved.
struct LoginBundle {
    QString name;   ///< the bundle name, from the check
    QString paste;
    QString agent;
    QString url;
    QString hosts;
};

/// Are logins held for HELDDIR meant for PROJECTDIR? Both must be set, name the same folder, and hold no "..".
bool loginsHeldFor(const QString &heldDir, const QString &projectDir);

/// Keeps LOGIN in LOGINS, replacing the one of the same name.
void upsertLogin(QList<LoginBundle> &logins, const LoginBundle &login);

/// Returns the bundle folder of PROJECTDIR when it holds a bundle, else "".
QString loginBundleDir(const QString &projectDir);

#ifdef HTTRAQT_HAVE_BUNDLES
/// Names and checks BUNDLE with the engine, and writes nothing. Needs hts_init() to have run.
LoginBundleResult loginBundleCheck(const LoginBundle &bundle);

/// Writes each of LOGINS into DIR, which is created owner-only, and returns the engine's error for each refused one.
/// Needs hts_init() to have run.
QStringList loginWriteBundles(const QList<LoginBundle> &logins, const QString &dir);
#endif

#endif
