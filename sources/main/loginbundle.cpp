// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "loginbundle.h"
#include "projectfiles.h"
#include "translator.h"

#include <QDateTime>
#include <QNetworkCookie>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <algorithm>
#include <cstring>
#include <set>

#include <htsglobal.h>
#include <httrack-library.h>

#include "scanrules.h"

// The host as the engine compares it: ASCII and lower case.
static QString asciiHost(const QUrl &url)
{
    return QString::fromLatin1(QUrl::toAce(url.host())).toLower();
}

bool isWebUrl(const QUrl &url)
{
    return (url.scheme() == "http" || url.scheme() == "https") && !url.host().isEmpty();
}

// A bare host is what most people type. As in WinHTTrack, a port number does not read as a scheme.
static QString withScheme(const QString &address)
{
    return address.contains(":/") ? address : "http://" + address;
}

QUrl loginTypedUrl(const QString &typed)
{
    const QString t = typed.trimmed();
    return t.isEmpty() ? QUrl() : QUrl(withScheme(t));
}

// Returns the page one box word opens, or "" for a rule. The test is the crawl's, so both open the same page.
static QString wordStartUrl(const QString &word)
{
    if (word.isEmpty() || word.startsWith('+') || word.startsWith('-')) {
        return QString();
    }

    return withScheme(word);
}

QString loginPickAddress(const QString &box, int caret, int *begin, int *end)
{
    const int n = box.size();
    QString first;

    *begin = *end = n;

    for (int i = 0; i < n;) {
        while (i < n && isEngineBlank(box[i])) {
            i++;
        }

        const int b = i;

        while (i < n && !isEngineBlank(box[i])) {
            i++;
        }

        const QString start = wordStartUrl(box.mid(b, i - b));

        if (start.isEmpty()) {
            continue;
        }

        // The caret can sit at the end of the word.
        if (b <= caret && caret <= i) {
            *begin = b;
            *end = i;
            return start;
        }

        if (first.isEmpty()) {
            first = start;
            *begin = b;
            *end = i;
        }
    }

    return first;
}

int loginFindAddress(const QString &box, const QUrl &start, int rank, int *begin, int *end)
{
    const QUrl want = start.adjusted(QUrl::RemoveFragment);
    int count = 0;

    for (int i = 0, n = box.size(); i < n;) {
        while (i < n && isEngineBlank(box[i])) {
            i++;
        }

        const int b = i;

        while (i < n && !isEngineBlank(box[i])) {
            i++;
        }

        const QString word = wordStartUrl(box.mid(b, i - b));

        if (word.isEmpty() || QUrl(word).adjusted(QUrl::RemoveFragment) != want) {
            continue;
        }

        if (count++ == rank) {
            *begin = b;
            *end = i;
        }
    }

    return count;
}

QUrl pickLanded(const QUrl &landed, const QUrl &start)
{
    return isWebUrl(landed) ? landed : start;
}

QString loginSafeUrl(const QUrl &url)
{
    if (!isWebUrl(url)) {
        return QString();
    }

    return QString::fromUtf8(url.toEncoded(QUrl::RemoveUserInfo | QUrl::RemoveFragment));
}

QString loginHostList(const QList<QUrl> &urls, int maxBytes)
{
    std::set<QString> seen;
    QString list;

    for (const QUrl &u : urls) {
        if (!isWebUrl(u)) {
            continue;
        }

        const QString host = asciiHost(u);

        if (host.isEmpty() || !seen.insert(host).second) {
            continue;
        }

        const QString next = list.isEmpty() ? host : list + "," + host;

        if (next.toUtf8().size() > maxBytes) {
            break;
        }

        list = next;
    }

    return list;
}

static bool plainHost(const QString &d)
{
    static const QRegularExpression ok("^\\.?[A-Za-z0-9_.-]+$");
    return ok.match(d).hasMatch();
}

static bool noControl(const QString &s)
{
    return !s.contains('\t') && !s.contains('\r') && !s.contains('\n') && !s.contains(QChar(0));
}

// Can the engine's cookies.txt reader take C? DOMAIN gets its ASCII domain without the leading dot.
static bool cookieFits(const QNetworkCookie &c, QString *domain)
{
    *domain = QString::fromLatin1(QUrl::toAce(c.domain().startsWith('.') ? c.domain().mid(1) : c.domain()));
    const QString name = QString::fromUtf8(c.name());
    const QString value = QString::fromUtf8(c.value());
    const QString path = c.path().isEmpty() ? QString("/") : c.path();
    const QString shown = c.domain().startsWith('.') ? "." + *domain : *domain;

    return !name.isEmpty() && plainHost(shown) && shown.toUtf8().size() <= loginMaxDomain
           && path.toUtf8().size() <= loginMaxPath && c.name().size() + c.value().size() <= loginMaxNameValue
           && noControl(name) && noControl(value) && noControl(path);
}

int loginCookiesDropped(const QList<QNetworkCookie> &cookies)
{
    int dropped = 0;
    QString domain;

    for (const QNetworkCookie &c : cookies) {
        dropped += cookieFits(c, &domain) ? 0 : 1;
    }

    return dropped;
}

QString loginCookiesText(const QList<QNetworkCookie> &cookies)
{
    QString text = "# Netscape HTTP Cookie File\n";

    for (const QNetworkCookie &c : cookies) {
        QString domain;

        if (!cookieFits(c, &domain)) {
            continue;
        }

        const QString name = QString::fromUtf8(c.name());
        const QString value = QString::fromUtf8(c.value());
        const QString path = c.path().isEmpty() ? QString("/") : c.path();
        const bool domainCookie = c.domain().startsWith('.');
        const QString shown = domainCookie ? "." + domain : domain;
        const qint64 expires = c.isSessionCookie() ? 0 : c.expirationDate().toSecsSinceEpoch();

        text += QString("%1%2\t%3\t%4\t%5\t%6\t%7\t%8\n")
                .arg(c.isHttpOnly() ? "#HttpOnly_" : "", shown, domainCookie ? "TRUE" : "FALSE", path,
                     c.isSecure() ? "TRUE" : "FALSE", QString::number(expires), name, value);
    }

    return text;
}

// The host to compare, as WinHTTrack's comparableHost(): ASCII, lower case, no final dot, no leading "www.".
static QString comparableHost(const QUrl &url)
{
    QString host = asciiHost(url);

    while (host.endsWith('.')) {
        host.chop(1);
    }

    return host.startsWith("www.") ? host.mid(4) : host;
}

bool loginMovedHost(const QUrl &start, const QUrl &landed)
{
    const QString from = comparableHost(start);
    const QString to = comparableHost(landed);
    return !from.isEmpty() && !to.isEmpty() && from != to;
}

QList<LoginNotice> loginNotices(const QUrl &start, const QString &landed, const QList<QNetworkCookie> &cookies,
                                const LoginBundleResult &result, const std::function<QString(int)> &tr)
{
    QList<LoginNotice> notices;
    const int dropped = loginCookiesDropped(cookies) + result.dropped;

    if (loginMovedHost(start, QUrl(landed))) {
        notices.append({tr(_LOGIN_MOVED).replace("%s", landed), true});
    }

    if (dropped > 0) {
        notices.append({tr(_LOGIN_DROPPED).replace("%d", QString::number(dropped)), false});
    }

    notices.append({result.cookies == 0 ? tr(_LOGIN_NO_COOKIES)
                    : tr(_LOGIN_COOKIES).replace("%d", QString::number(result.cookies)), false});
    return notices;
}

bool loginsHeldFor(const QString &heldDir, const QString &projectDir)
{
    // Refuse "..": cleanPath folds it lexically, but the kernel resolves it after symlinks.
    const auto hasDotDot = [](const QString &p) {
        return QDir::fromNativeSeparators(p).split('/').contains("..");
    };

    return !heldDir.isEmpty() && !projectDir.isEmpty() && !hasDotDot(heldDir) && !hasDotDot(projectDir)
           && QDir::cleanPath(heldDir) == QDir::cleanPath(projectDir);
}

void upsertLogin(QList<LoginBundle> &logins, const LoginBundle &login)
{
    for (LoginBundle &b : logins) {
        if (b.name == login.name) {
            b = login;
            return;
        }
    }

    logins.append(login);
}

QStringList loginBundleFiles(const QString &projectDir)
{
    QStringList found;

    if (projectDir.isEmpty()) {
        return found;
    }

    // The mirror root may also hold a page an older engine saved as "*.hts".
    static const QByteArray bom("\xEF\xBB\xBF");
    static const QByteArray magic("# HTTrack bundle ");
    const QDir dir(projectDir);
    const QStringList exact = dir.entryList(QStringList("*.hts"), QDir::Files | QDir::Hidden | QDir::CaseSensitive);

    for (const QString &f : dir.entryList(QStringList("*.hts"), QDir::Files | QDir::Hidden)) {
        const QString stem = f.left(f.size() - 4);
        const QString opened = stem + ".hts";

        // The engine opens "<name>.hts", which a disk that ignores case also finds as "<name>.HTS".
        if (f != opened && (exact.contains(opened) || !QFileInfo::exists(dir.filePath(opened)))) {
            continue;
        }

        if (hts_bundle_name_refusal(stem.toUtf8().constData()) != nullptr) {
            continue;
        }

        QFile file(dir.filePath(f));

        // The engine refuses to start on a bundle it cannot read, so Clear deletes it.
        if (!file.open(QIODevice::ReadOnly)) {
            found << f;
            continue;
        }

        QByteArray head = file.read(bom.size() + magic.size());

        if (head.startsWith(bom)) {
            head.remove(0, bom.size());
        }

        if (head.startsWith(magic)) {
            found << f;
        }
    }

    return found;
}

QSet<QString> loginBundleNamesFor(const QSet<QString> &names, const QString &file, bool ignoreCase)
{
    QSet<QString> found;

    for (const QString &n : names) {
        if (n.compare(file, ignoreCase ? Qt::CaseInsensitive : Qt::CaseSensitive) == 0) {
            found.insert(n);
        }
    }

    return found;
}

QString loginBundleDir(const QString &projectDir)
{
    return loginBundleFiles(projectDir).isEmpty() ? QString() : projectDir;
}

/// Runs the engine's bundle writer on BUNDLE, into FOLDER unless DRYRUN. LOGIN is the login line, "" for none.
/// NAME, when set, is the bundle's name, and MERGE merges into it.
static LoginBundleResult bundleRun(const LoginBundle &bundle, const QString &folder, bool dryRun,
                                   const QString &login = QString(), const QString &name = QString(), bool merge = false)
{
    LoginBundleResult r;
    hts_paste_result res;
    memset(&res, 0, sizeof(res));
    res.size = sizeof(res);

    const QByteArray paste = bundle.paste.toUtf8();
    const QByteArray dir = folder.toUtf8();
    const QByteArray agent = bundle.agent.toUtf8();
    const QByteArray url = bundle.url.toUtf8();
    const QByteArray hosts = bundle.hosts.toUtf8();
    const unsigned int flags = HTS_PASTE_KEEP_EMPTY | (dryRun ? HTS_PASTE_DRY_RUN : 0u);
    const QByteArray page = login.toUtf8();
    const QByteArray given = name.toUtf8();
    hts_bundle_args args;
    memset(&args, 0, sizeof(args));
    args.size = sizeof(args);
    args.paste = paste.constData();
    args.folder = dir.isEmpty() ? nullptr : dir.constData();
    args.agent = agent.isEmpty() ? nullptr : agent.constData();
    args.url = url.constData();
    args.hosts = hosts.isEmpty() ? nullptr : hosts.constData();
    args.flags = flags | (merge ? HTS_PASTE_MERGE : 0u);
    args.login = page.isEmpty() ? nullptr : page.constData();
    args.name = given.isEmpty() ? nullptr : given.constData();
    r.ok = hts_bundle_write(&args, &res);
    r.note = QString::fromUtf8(res.note);
    r.name = QString::fromUtf8(res.name);
    r.url = QString::fromUtf8(res.url);
    r.error = QString::fromUtf8(res.error);
    r.cookies = res.cookies;
    r.dropped = res.dropped;
    return r;
}

LoginBundleResult loginBundleCheck(const LoginBundle &bundle)
{
    return bundleRun(bundle, QString(), true);
}

QList<LoginBundle> takeLoginsInUse(QList<LoginBundle> &held, const QString &urls, const QString &listFile,
                                   QString *error)
{
    QList<LoginBundle> used;
    error->clear();

    if (held.isEmpty()) {
        return used;
    }

    // The crawl only logs a -%L file it cannot read, so that file names no login.
    QFile list(listFile);
    const QByteArray path = !listFile.isEmpty() && QFileInfo(listFile).isFile() && list.open(QIODevice::ReadOnly)
                            ? listFile.toUtf8() : QByteArray();
    const QByteArray words = urls.toUtf8();
    char **names = nullptr;
    char why[256] = "";

    if (hts_bundle_names_in_use_checked(words.constData(), path.isEmpty() ? nullptr : path.constData(), &names, why,
                                        sizeof(why)) < 0) {
        *error = why[0] != '\0' ? QString::fromUtf8(why) : QString("the addresses were refused");
        return used;
    }

    QStringList inUse;

    for (int i = 0; names[i] != nullptr; i++) {
        inUse << QString::fromUtf8(names[i]);
    }

    hts_bundle_names_free(names);

    for (auto it = held.begin(); it != held.end();) {
        if (inUse.contains(it->name)) {
            used.append(*it);
            it = held.erase(it);
        } else {
            ++it;
        }
    }

    return used;
}

QStringList loginWriteBundles(const QList<LoginBundle> &logins, const QString &dir)
{
    QStringList errors;

    // The engine writes each file owner-only. DIR is the mirror root, so its mode stays.
    QDir().mkpath(dir);

    for (const LoginBundle &b : logins) {
        const LoginBundleResult r = bundleRun(b, dir, false);

        if (!r.ok) {
            errors << r.error;
        }
    }

    return errors;
}

LoginBundleResult loginRewriteBundle(const LoginBundle &bundle, const QString &login, const QString &dir,
                                     const QString &name, bool merge)
{
    // An empty name would let the engine name the file from the address.
    if (name.isEmpty()) {
        LoginBundleResult r;
        r.error = "the bundle has no name";
        return r;
    }

    return bundleRun(bundle, dir, false, login, name, merge);
}

/// Returns DOMAIN as the engine stores it: lower-case ASCII, without a leading dot, a port or IPv6 brackets.
/// Returns "" for a host Qt and the engine may encode differently.
static QString cookieKeyDomain(QString d)
{
    if (d.startsWith('.')) {
        d.remove(0, 1);
    }

    if (d.startsWith('[')) {
        const int end = d.indexOf(']');
        d = end < 0 ? QString() : d.mid(1, end - 1);
    } else if (d.count(':') == 1) {
        d.truncate(d.indexOf(':'));
    }

    bool ascii = true;

    for (QChar &c : d) {
        ascii = ascii && c.unicode() < 0x80;
        c = c.unicode() < 0x80 ? c.toLower() : c;
    }

    if (ascii) {
        return d;
    }

    // Qt maps with UTS46 but the engine does not, so a host is keyed only where the mapping changes nothing.
    const QByteArray ace = QUrl::toAce(d);
    return !ace.isEmpty() && QUrl::fromAce(ace, QUrl::IgnoreIDNWhitelist) == d ? QString::fromLatin1(ace) : QString();
}

/// Returns the identity of the cookie on the cookies.txt LINE, as the engine compares two cookies: its domain, path
/// and name, joined by tabs. Returns "" for another line.
static QString cookieLineKey(QByteArray line)
{
    if (line.endsWith('\r')) {
        line.chop(1);
    }

    // As curl writes it, an HttpOnly cookie is a line that looks like a comment.
    if (line.startsWith("#HttpOnly_")) {
        line.remove(0, 10);
    } else if (line.startsWith('#')) {
        return QString();
    }

    const QList<QByteArray> fields = line.split('\t');

    // Like the engine, an eighth field is only its HttpOnly mark.
    if (fields.size() < 7 || fields.size() > 8 || (fields.size() == 8 && fields[7] != "HttpOnly")
            || fields[5].isEmpty()) {
        return QString();
    }

    const QString domain = cookieKeyDomain(QString::fromUtf8(fields[0]));
    return domain.isEmpty() ? QString() : domain + '\t' + QString::fromUtf8(fields[2]) + '\t'
           + QString::fromUtf8(fields[5]);
}

QStringList loginCookieKeys(const QString &text)
{
    QStringList keys;

    for (const QString &line : text.split('\n')) {
        const QString k = cookieLineKey(line.toUtf8());

        if (!k.isEmpty() && !keys.contains(k)) {
            keys << k;
        }
    }

    return keys;
}

bool dropLoginCookies(const QString &file, const QStringList &keys)
{
    QFile in(file);

    if (keys.isEmpty() || !in.exists()) {
        return true;
    }

    if (isLinkFile(file) || !in.open(QIODevice::ReadOnly)) {
        return false;
    }

    const QList<QByteArray> lines = in.readAll().split('\n');
    in.close();
    const QSet<QString> drop(keys.begin(), keys.end());
    QList<QByteArray> kept;

    for (const QByteArray &line : lines) {
        if (!drop.contains(cookieLineKey(line))) {
            kept << line;
        }
    }

    if (kept.size() == lines.size()) {
        return true;
    }

    const QByteArray text = kept.join('\n');
    QSaveFile out(file);
    return out.open(QIODevice::WriteOnly) && out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
           && out.write(text) == text.size() && out.commit();
}

QStringList forgetLoginFiles(const QString &projectDir, QStringList keys, const QSet<QString> *cleared,
                             const QSet<QString> &unapplied)
{
    QDir dir(projectDir);
    QStringList keep;
    QStringList deleted;

    for (const QString &f : loginBundleFiles(projectDir)) {
        QFile bundle(dir.filePath(f));
        const QByteArray text = bundle.open(QIODevice::ReadOnly) ? bundle.readAll() : QByteArray();
        bundle.close();

        if (cleared == nullptr || !loginBundleNamesFor(*cleared, f).isEmpty()) {
            dir.remove(f);
            deleted << loginCookieKeys(QString::fromUtf8(text));
        } else if (!loginBundleNamesFor(unapplied, f).isEmpty()) {
            // The crawl never loaded this login, so cookies.txt holds the old values and the bundle wins next time.
            keys << loginCookieKeys(QString::fromUtf8(text));
        } else {
            // A login made after Clear wrote this bundle, so it stays signed in.
            keep << loginCookieKeys(QString::fromUtf8(text));
        }
    }

    for (const QString &k : keep) {
        keys.removeAll(k);
    }

    // Added after the keep, because the crawl reloads a cleared bundle too, so a cookie it shares may hold its value.
    keys << deleted;

    QStringList failed;

    // The engine saves the bundle cookies into cookies.txt, so the next mirror would still be signed in.
    for (const QString &jar : {
                QString("cookies.txt"), QString("hts-cache/cookies.txt")
            }) {
        if (!dropLoginCookies(QDir(projectDir).filePath(jar), keys)) {
            failed << QDir(projectDir).filePath(jar);
        }
    }

    return failed;
}

QString loginDropBundleSuffixes(const QString &urls, const QSet<QString> &names)
{
    // The engine's parser, hts_bundle_names_in_use_checked(), matches the suffix in any case.
    static const QRegularExpression suffix("#httrack-bundle=(\\S+)", QRegularExpression::CaseInsensitiveOption);
    QString out = urls;
    QRegularExpressionMatchIterator it = suffix.globalMatch(urls);
    QList<QRegularExpressionMatch> found;

    while (it.hasNext()) {
        found.prepend(it.next());
    }

    // Go backwards to keep the offsets valid.
    for (const QRegularExpressionMatch &m : found) {
        if (names.contains(m.captured(1))) {
            out.remove(m.capturedStart(), m.capturedLength());
        }
    }

    return out;
}

/// Reads FILE into LINES without the suffix of NAMES. Returns whether a line changed.
static bool listWithoutSuffixes(const QString &file, const QSet<QString> &names, QList<QByteArray> &lines)
{
    QFile in(file);

    if (names.isEmpty() || !in.open(QIODevice::ReadOnly)) {
        return false;
    }

    lines = in.readAll().split('\n');
    bool changed = false;

    for (QByteArray &line : lines) {
        // Latin-1 keeps every byte, and a bundle name is ASCII.
        const QString was = QString::fromLatin1(line);
        const QString now = loginDropBundleSuffixes(was, names);

        if (now != was) {
            line = now.toLatin1();
            changed = true;
        }
    }

    return changed;
}


bool listHasBundleSuffixes(const QString &file, const QSet<QString> &names)
{
    QList<QByteArray> lines;
    return listWithoutSuffixes(file, names, lines);
}


bool dropListBundleSuffixes(const QString &file, const QSet<QString> &names)
{
    QList<QByteArray> lines;

    if (!listWithoutSuffixes(file, names, lines)) {
        return !QFile::exists(file) || QFileInfo(file).isReadable();
    }

    if (isLinkFile(file)) {
        return false;
    }

    const QByteArray text = lines.join('\n');
    QSaveFile out(file);
    return out.open(QIODevice::WriteOnly) && out.write(text) == text.size() && out.commit();
}
