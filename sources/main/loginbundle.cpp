// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "loginbundle.h"

#include <QDateTime>
#include <QNetworkCookie>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <cstring>
#include <set>

#ifdef HTTRAQT_HAVE_BUNDLES
#include <htsglobal.h>
#include <httrack-library.h>
#endif

bool isWebUrl(const QUrl &url)
{
    return (url.scheme() == "http" || url.scheme() == "https") && !url.host().isEmpty();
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

    QStringList segments = url.path(QUrl::FullyEncoded).split('/');

    for (QString &s : segments) {
        const int semi = s.indexOf(';');

        if (semi >= 0) {
            s.truncate(semi);
        }
    }

    QUrl u;
    u.setScheme(url.scheme());
    u.setHost(url.host());
    u.setPort(url.port());
    u.setPath(segments.join('/'), QUrl::StrictMode);
    return QString::fromUtf8(u.toEncoded());
}

QString loginHostList(const QList<QUrl> &urls, int maxBytes)
{
    std::set<QString> seen;
    QString list;

    for (const QUrl &u : urls) {
        if (!isWebUrl(u)) {
            continue;
        }

        const QString host = QString::fromLatin1(QUrl::toAce(u.host())).toLower();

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

QString loginCookiesText(const QList<QNetworkCookie> &cookies)
{
    QString text = "# Netscape HTTP Cookie File\n";

    for (const QNetworkCookie &c : cookies) {
        const QString domain = QString::fromLatin1(QUrl::toAce(c.domain().startsWith('.') ? c.domain().mid(1) : c.domain()));
        const QString name = QString::fromUtf8(c.name());
        const QString value = QString::fromUtf8(c.value());
        const QString path = c.path().isEmpty() ? QString("/") : c.path();
        const bool domainCookie = c.domain().startsWith('.');
        const QString shown = domainCookie ? "." + domain : domain;

        if (name.isEmpty() || !plainHost(shown) || shown.toUtf8().size() > loginMaxDomain
                || path.toUtf8().size() > loginMaxPath || c.name().size() + c.value().size() > loginMaxNameValue
                || !noControl(name) || !noControl(value) || !noControl(path)) {
            continue;
        }

        const qint64 expires = c.isSessionCookie() ? 0 : c.expirationDate().toSecsSinceEpoch();

        text += QString("%1%2\t%3\t%4\t%5\t%6\t%7\t%8\n")
                .arg(c.isHttpOnly() ? "#HttpOnly_" : "", shown, domainCookie ? "TRUE" : "FALSE", path,
                     c.isSecure() ? "TRUE" : "FALSE", QString::number(expires), name, value);
    }

    return text;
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

QString loginBundleDir(const QString &projectDir)
{
    if (projectDir.isEmpty()) {
        return QString();
    }

    const QString dir = projectDir + "/hts-bundles";
    return QDir(dir).entryList(QStringList("*.hts"), QDir::Files).isEmpty() ? QString() : dir;
}

#ifdef HTTRAQT_HAVE_BUNDLES
static LoginBundleResult bundleRun(const LoginBundle &bundle, const QString &folder, bool dryRun)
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

    r.ok = hts_bundle_from_paste_hosts_checked(paste.constData(), dir.isEmpty() ? nullptr : dir.constData(),
            agent.isEmpty() ? nullptr : agent.constData(), url.constData(),
            hosts.isEmpty() ? nullptr : hosts.constData(), flags, &res);
    r.name = QString::fromUtf8(res.name);
    r.url = QString::fromUtf8(res.url);
    r.error = QString::fromUtf8(res.error);
    return r;
}

LoginBundleResult loginBundleCheck(const LoginBundle &bundle)
{
    return bundleRun(bundle, QString(), true);
}

QStringList loginWriteBundles(const QList<LoginBundle> &logins, const QString &dir)
{
    QStringList errors;

    // The files hold session cookies, so the folder is private too.
    QDir().mkpath(dir);
    QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    for (const LoginBundle &b : logins) {
        const LoginBundleResult r = bundleRun(b, dir, false);

        if (!r.ok) {
            errors << r.error;
        }
    }

    return errors;
}
#endif
