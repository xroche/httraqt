// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LOGINBUNDLE_H
#define LOGINBUNDLE_H

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <functional>

class QNetworkCookie;

/// The caps of the engine's cookies.txt reader: domain and path bytes, and name plus value bytes.
constexpr int loginMaxDomain = 255;
constexpr int loginMaxPath = 255;
constexpr int loginMaxNameValue = 4096;
/// The byte budget of the host list, which the engine stores in 1024 bytes.
constexpr int loginMaxHosts = 1000;

/// Is URL an http or https address with a host?
bool isWebUrl(const QUrl &url);

/// Returns the page the login opens from the URL box BOX, as WinHTTrack's browserLoginPickAddress: the address
/// under CARET, else the first one. Rules are skipped, and a bare host gets http://. BEGIN and END get the word's
/// range, so the login can replace it. Returns "" with both at BOX's end when the box holds no address.
QString loginPickAddress(const QString &box, int caret, int *begin, int *end);

/// Returns how many words of BOX open START, whatever their fragment. When RANK is below that count, BEGIN and END
/// get the range of the copy at RANK, counted from 0.
int loginFindAddress(const QString &box, const QUrl &start, int rank, int *begin, int *end);

/// Returns the page the address TYPED opens, where a bare host gets http://, or an empty URL for a blank one.
QUrl loginTypedUrl(const QString &typed);

/// Returns the address a login starts from: LANDED when it is a web address, else START.
QUrl pickLanded(const QUrl &landed, const QUrl &start);

/// Returns URL without userinfo and fragment, or "" for a non-web address.
/// The query stays because a crawl start can need it, as in WinHTTrack's browserLoginSafeUrl.
QString loginSafeUrl(const QUrl &url);

/// Returns the http and https hosts of URLS, each once, as a comma-separated list under MAXBYTES bytes.
QString loginHostList(const QList<QUrl> &urls, int maxBytes);

/// Returns COOKIES as a Netscape cookies.txt for the engine, without the ones it cannot carry.
QString loginCookiesText(const QList<QNetworkCookie> &cookies);

/// Returns how many of COOKIES loginCookiesText() leaves out.
int loginCookiesDropped(const QList<QNetworkCookie> &cookies);

/// Does LANDED end on another host than START? Letter case, a final dot and a leading "www." do not count.
/// False when either has no host, as in WinHTTrack's browserLoginMovedHost.
bool loginMovedHost(const QUrl &start, const QUrl &landed);

/// A message to show once a login is kept.
struct LoginNotice {
    QString text;
    bool warning = false;
};


/// What the engine says about a login bundle.
struct LoginBundleResult {
    bool ok = false;
    QString name;
    QString url;    ///< the start URL to use, ending with the bundle suffix
    QString error;
    QString note;   ///< why an update in place wrote a plain bundle instead, or ""
    int cookies = 0;    ///< the cookies the bundle keeps
    int dropped = 0;    ///< the cookies the engine left out
};

/// Returns the messages, in WinHTTrack's order, for a login from START that ended on LANDED with the browser's
/// COOKIES and the engine's check RESULT. TR turns a translator id into its text.
QList<LoginNotice> loginNotices(const QUrl &start, const QString &landed, const QList<QNetworkCookie> &cookies,
                                const LoginBundleResult &result, const std::function<QString(int)> &tr);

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

/// Returns PROJECTDIR's lower-case "*.hts" files that start with the engine's bundle header, after an optional BOM.
QStringList loginBundleFiles(const QString &projectDir);

/// Returns the names in NAMES that open the bundle FILE: FILE itself, and with IGNORECASE the names that differ only in
/// case. The default is true on Windows and macOS, whose disks ignore case.
QSet<QString> loginBundleNamesFor(const QSet<QString> &names, const QString &file,
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
                                  bool ignoreCase = true);
#else
                                  bool ignoreCase = false);
#endif

/// Returns PROJECTDIR when it holds a login bundle, else "".
QString loginBundleDir(const QString &projectDir);

/// Names and checks BUNDLE with the engine, and writes nothing. Needs hts_init() to have run.
LoginBundleResult loginBundleCheck(const LoginBundle &bundle);

/// Moves out of HELD the logins whose bundle the start addresses URLS or the -%L file LISTFILE name, in held order.
/// When the engine refuses the addresses, as the crawl would, moves nothing and sets ERROR to why.
QList<LoginBundle> takeLoginsInUse(QList<LoginBundle> &held, const QString &urls, const QString &listFile,
                                   QString *error);

/// Writes each of LOGINS into DIR, owner-only, and returns the engine's error for each refused one.
/// Needs hts_init() to have run.
QStringList loginWriteBundles(const QList<LoginBundle> &logins, const QString &dir);

/// Returns the cookies of the cookies.txt lines in TEXT, such as a bundle or a paste, each as the engine tells two
/// cookies apart: its domain in lower-case ASCII without a leading dot, its path and its name, joined by tabs.
QStringList loginCookieKeys(const QString &text);

/// Rewrites the cookies.txt FILE, in one step, without the cookies of KEYS from loginCookieKeys(), whatever their
/// value. Every other line stays byte for byte. Returns false when the file is a link or cannot be rewritten.
bool dropLoginCookies(const QString &file, const QStringList &keys);

/// Deletes the bundles of the project in PROJECTDIR, and the cookies of KEYS and of those bundles from its cookies.txt.
/// With CLEARED, deletes only the bundles it names, and keeps the cookies of the others unless UNAPPLIED names them
/// or a deleted bundle has them too.
/// Returns the cookie files it could not rewrite.
QStringList forgetLoginFiles(const QString &projectDir, QStringList keys, const QSet<QString> *cleared,
                             const QSet<QString> &unapplied = {});

/// Returns URLS without the "#httrack-bundle=" suffix of each bundle in NAMES.
QString loginDropBundleSuffixes(const QString &urls, const QSet<QString> &names);

/// Does the address list FILE hold the "#httrack-bundle=" suffix of a bundle in NAMES?
bool listHasBundleSuffixes(const QString &file, const QSet<QString> &names);

/// Removes those suffixes from FILE and keeps every other byte. Returns false when it cannot, or FILE is a link.
bool dropListBundleSuffixes(const QString &file, const QSet<QString> &names);

/// Merges BUNDLE's login into bundle NAME in DIR. LOGIN replaces its login line, and "" keeps the old one.
/// When the engine cannot merge, it writes the plain bundle and the result's note says why.
/// Without MERGE, replaces the file with the plain bundle. Writes nothing and sets the error when the engine refuses it.
LoginBundleResult loginRewriteBundle(const LoginBundle &bundle, const QString &login, const QString &dir,
                                     const QString &name, bool merge = true);

#endif
