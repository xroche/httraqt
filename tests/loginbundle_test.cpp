// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDateTime>
#include <QNetworkCookie>
#include <cstdio>
#include "loginbundle.h"

#ifdef HTTRAQT_HAVE_BUNDLES
#include <httrack-library.h>
#endif

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static QNetworkCookie cookie(const QByteArray &name, const QByteArray &value, const QString &domain)
{
    QNetworkCookie c(name, value);
    c.setDomain(domain);
    c.setPath("/");
    return c;
}

static void testSafeUrl()
{
    expect(loginSafeUrl(QUrl("https://user:pw@example.com/a?x=1#frag")) == "https://example.com/a?x=1", "drops userinfo and fragment");
    expect(loginSafeUrl(QUrl("https://example.com/a?token=abc&page=2&Password=z")) == "https://example.com/a?page=2", "drops secret query items");
    expect(loginSafeUrl(QUrl("https://example.com/a?access_token=abc")) == "https://example.com/a", "drops the whole query when only secrets remain");
    expect(loginSafeUrl(QUrl("https://example.com/p/q")) == "https://example.com/p/q", "keeps a plain address");
}

static void testHosts()
{
    const QList<QUrl> urls = {QUrl("https://Example.com/a"), QUrl("https://sso.example.org/"), QUrl("https://example.com/b"),
                              QUrl("about:blank"), QUrl("ftp://ftp.example.com/")
                             };
    expect(loginHostList(urls, 1000) == "example.com,sso.example.org", "each http host once, lower case");
    expect(loginHostList(urls, 15) == "example.com", "stops before the byte budget");
    expect(loginHostList(QList<QUrl>(), 100).isEmpty(), "no pages, no hosts");
}

static void testCookies()
{
    QNetworkCookie hostOnly = cookie("sid", "abc", "www.example.com");
    QNetworkCookie wide = cookie("pref", "1", ".example.com");
    wide.setHttpOnly(true);
    wide.setSecure(true);
    wide.setExpirationDate(QDateTime::fromSecsSinceEpoch(2000000000));
    QNetworkCookie badName = cookie("a\tb", "v", "example.com");
    QNetworkCookie badHost = cookie("n", "v", "evil.com@example.com");
    QNetworkCookie big = cookie("n", QByteArray(5000, 'x'), "example.com");

    int skipped = 0;
    const QString text = loginCookiesText({hostOnly, wide, badName, badHost, big}, &skipped);
    const QStringList lines = text.split('\n', Qt::SkipEmptyParts);

    expect(skipped == 3, "skips a tab in a name, a host with @ and a value over the budget");
    expect(lines.size() == 3, "a header and two cookie lines");
    expect(lines.value(1) == "www.example.com\tFALSE\t/\tFALSE\t0\tsid\tabc", "a session cookie is host-only");
    expect(lines.value(2) == "#HttpOnly_.example.com\tTRUE\t/\tTRUE\t2000000000\tpref\t1", "a domain cookie keeps HttpOnly, Secure and expiry");
    expect(loginCookiesText({}, nullptr) == "# Netscape HTTP Cookie File\n", "no cookie, only the header");
}

#ifdef HTTRAQT_HAVE_BUNDLES
static void testEngine()
{
    hts_init();

    LoginBundle b;
    b.url = "https://www.example.com/account";
    b.agent = "TestAgent/1.0";
    b.hosts = "www.example.com,sso.example.org";
    int skipped = 0;
    b.paste = loginCookiesText({cookie("sid", "abc", "www.example.com"), cookie("idp", "1", "sso.example.org")}, &skipped);

    const LoginBundleResult r = loginBundleRun(b, QString(), true);
    expect(r.ok, "the engine accepts a login");
    expect(r.name == "example.com", "the bundle is named by registrable domain");
    expect(r.url.startsWith("https://www.example.com/account") && r.url.contains("#httrack-bundle=example.com"), "the address carries the suffix");
    expect(r.cookies == 2, "both hosts keep their cookie");

    LoginBundle empty = b;
    empty.paste = loginCookiesText({}, nullptr);
    expect(loginBundleRun(empty, QString(), true).ok, "a login with no cookie is kept");

    // Control: the check must be able to fail.
    LoginBundle bad = b;
    bad.url = "not a url";
    expect(!loginBundleRun(bad, QString(), true).ok, "the engine refuses a bad address");
}
#endif

int main()
{
    testSafeUrl();
    testHosts();
    testCookies();
#ifdef HTTRAQT_HAVE_BUNDLES
    testEngine();
#endif

    if (failures == 0) {
        std::printf("ok\n");
    }

    return failures ? 1 : 0;
}
