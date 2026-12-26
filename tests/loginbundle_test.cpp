// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QTemporaryDir>
#include <QNetworkCookie>
#include <cstdio>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif
#include "loginbundle.h"
#include "testperms.h"
#include "translator.h"

#include <httrack-library.h>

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

static QString safe(const char *url)
{
    return loginSafeUrl(QUrl::fromEncoded(url));
}

static void testSafeUrl()
{
    expect(safe("https://user:pw@example.com/a?x=1#frag") == "https://example.com/a?x=1", "drops userinfo and fragment, keeps the query");
    expect(safe("https://example.com:8443/p/q") == "https://example.com:8443/p/q", "keeps scheme, host, port and path");
    expect(safe("http://example.com/s?a=1&b=2+c") == "http://example.com/s?a=1&b=2+c", "keeps http and a query of several parts");
    expect(safe("https://example.com/a?r=https%3A%2F%2Fx.org%2F%3Ft%3D1") == "https://example.com/a?r=https%3A%2F%2Fx.org%2F%3Ft%3D1", "keeps a nested address in the query");
    expect(safe("https://example.com/a;x=1/b;y=2?q=1") == "https://example.com/a;x=1/b;y=2?q=1", "keeps a parameter in each path segment");
    expect(safe("https://example.com/a?b=%2Fc#t=1") == "https://example.com/a?b=%2Fc", "keeps an encoded query byte, drops the fragment");
    expect(safe("https://user@example.com/") == "https://example.com/", "drops a user name alone");
    expect(safe("https://example.com/a@b/c") == "https://example.com/a@b/c", "keeps an @ in the path");
    expect(safe("https://example.com") == "https://example.com", "keeps an address without a path");
    expect(safe("https://xn--bcher-kva.example/a") == "https://xn--bcher-kva.example/a", "keeps an ACE host");
    expect(safe("https://example.com/a%2Fb%20c/d") == "https://example.com/a%2Fb%20c/d", "keeps an encoded slash and space in the path");
    expect(safe("about:blank").isEmpty(), "refuses a non-web address");
    expect(safe("https:///x").isEmpty(), "refuses an address without a host");
    expect(safe("file:///etc/passwd").isEmpty(), "refuses a file address");
}

static void testPick()
{
    const QUrl start("https://start.example/x");
    expect(pickLanded(QUrl("https://landed.example/y"), start) == QUrl("https://landed.example/y"), "keeps a web landing");
    expect(pickLanded(QUrl("about:blank"), start) == start, "falls back on a blank page");
    expect(pickLanded(QUrl(), start) == start, "falls back on no page");
    expect(pickLanded(QUrl("https:///nohost"), start) == start, "falls back on a landing without a host");
    expect(pickLanded(QUrl("ftp://f.example/"), start) == start, "falls back on a non-web scheme");
    expect(isWebUrl(QUrl("http://a.example")) && !isWebUrl(QUrl("http://")), "a web address needs a host");
    expect(!isWebUrl(QUrl("httpx://a.example/login")) && !isWebUrl(QUrl("ftp://a.example/login")),
           "only http and https are web schemes");
}

// The address loginPickAddress() picks in BOX with the caret at CARET, and the range it would replace.
static bool picks(const char *box, int caret, const char *url, int begin, int end)
{
    int b = -1;
    int e = -1;
    const QString got = loginPickAddress(QString::fromUtf8(box), caret, &b, &e);
    return got == QString::fromUtf8(url) && b == begin && e == end;
}

static void testPickAddress()
{
    expect(picks("a.example/x b.example", 14, "http://b.example", 12, 21), "takes the word under the caret");
    expect(picks("a.example/x b.example", 12, "http://b.example", 12, 21), "takes the word starting at the caret");
    expect(picks("a.example b.example", 19, "http://b.example", 10, 19), "takes the word ending at the caret");
    expect(picks("a.example\nb.example", 9, "http://a.example", 0, 9), "splits on a newline");
    // A no-break space, which QChar::isSpace() counts and the engine does not.
    expect(picks("a.example\xc2\xa0" "b.example", 0, "http://a.example\xc2\xa0" "b.example", 0, 19),
           "splits only where the engine does");
    expect(picks("+*.gif https://a.example/ -*.zip", 2, "https://a.example/", 7, 25), "skips a rule under the caret");
    expect(picks("  https://a.example/  b.example", 21, "https://a.example/", 2, 20), "takes the first address off any word");
    expect(picks("file:/x", 0, "file:/x", 0, 7), "keeps a one-slash scheme");
    expect(picks("+*.gif -*.zip", 0, "", 13, 13), "finds nothing in rules alone");
    expect(picks("", 0, "", 0, 0), "finds nothing in an empty box");
}

// Is the copy of START at RANK in BOX found at the range BEGIN to END?
static bool findsAgain(const char *box, const char *start, int rank, int begin, int end)
{
    int b = -1;
    int e = -1;
    return loginFindAddress(QString::fromUtf8(box), QUrl(start), rank, &b, &e) > rank && b == begin && e == end;
}

static void testFindAddress()
{
    expect(findsAgain("a.example/#httrack-bundle=a b.example", "http://a.example/", 0, 0, 27),
           "finds the address with its bundle suffix");
    expect(findsAgain("a.example/\nb.example", "http://a.example/", 0, 0, 10), "finds the address once Clear took its suffix");
    expect(findsAgain("b.example a.example/", "http://a.example/", 0, 10, 20), "finds the address where it moved");
    expect(findsAgain("a.example/ a.example/ a.example/", "http://a.example/", 1, 11, 21), "takes the copy at its rank");
    expect(findsAgain("x.org/ a.example/ a.example/", "http://a.example/", 0, 7, 17),
           "keeps the rank when Clear shortens a word before it");
    expect(findsAgain("+a.example/ a.example/", "http://a.example/", 0, 12, 22), "skips a rule");
    int b = -1;
    int e = -1;
    expect(loginFindAddress("a.example/#httrack-bundle=x a.example/", QUrl("http://a.example/"), -1, &b, &e) == 2 && b == -1,
           "counts every copy and writes no range below rank 0");
    expect(loginFindAddress("b.example a.example/x", QUrl("http://a.example/"), 0, &b, &e) == 0, "a changed address is gone");
    expect(loginFindAddress("", QUrl("http://a.example/"), 0, &b, &e) == 0, "an empty box holds nothing");
    expect(loginTypedUrl(" a.example:8080/x ") == QUrl("http://a.example:8080/x"), "a bare host gets http://");
    expect(loginTypedUrl("https://a.example/") == QUrl("https://a.example/"), "a typed scheme stays");
    expect(loginTypedUrl("  ").isEmpty(), "a blank address opens nothing");
}

static void testHosts()
{
    const QList<QUrl> urls = {QUrl("https://Example.com/a"), QUrl("https://sso.example.org/"), QUrl("https://example.com/b"),
                              QUrl("about:blank"), QUrl("ftp://ftp.example.com/")
                             };
    expect(loginHostList(urls, 1000) == "example.com,sso.example.org", "each http host once, lower case");
    expect(loginHostList(urls, 15) == "example.com", "stops before the byte budget");
    expect(loginHostList(QList<QUrl>(), 100).isEmpty(), "no pages, no hosts");

    // "a.example,b.example" is 19 bytes, so the budget decides at 19 and 18.
    const QList<QUrl> two = {QUrl("https://a.example/"), QUrl("https://b.example/")};
    expect(loginHostList(two, 19) == "a.example,b.example", "a list of exactly the budget fits");
    expect(loginHostList(two, 18) == "a.example", "a list one byte over the budget is cut");

    // A host that overflows the budget ends the list, even when a shorter one follows.
    const QList<QUrl> skip = {QUrl("https://a.example/"), QUrl("https://long-host-name.example/"), QUrl("https://b.ex/")};
    expect(loginHostList(skip, 20) == "a.example", "a short host after an overflowing one is not added");

    QUrl comma;
    comma.setScheme("https");
    comma.setHost("a,b.example", QUrl::TolerantMode);
    expect(loginHostList({comma}, 1000).isEmpty(), "a host with a comma is refused by the URL parser");

    expect(loginHostList({QUrl("https://b\xc3\xbc" "cher.de/")}, 1000) == "xn--bcher-kva.de", "an IDN host is sent as ACE");
}

static QString hostOf(int labels, int len)
{
    QStringList l;

    for (int i = 0; i < labels; i++) {
        l << QString(len, 'a');
    }

    return l.join('.');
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

    const QString text = loginCookiesText({hostOnly, wide, badName, badHost, big});
    const QStringList lines = text.split('\n', Qt::SkipEmptyParts);

    expect(lines.size() == 3, "a header and two cookie lines, so a tab in a name, a host with @ and a big value are skipped");
    expect(lines.value(1) == "www.example.com\tFALSE\t/\tFALSE\t0\tsid\tabc", "a session cookie is host-only");
    expect(lines.value(2) == "#HttpOnly_.example.com\tTRUE\t/\tTRUE\t2000000000\tpref\t1", "a domain cookie keeps HttpOnly, Secure and expiry");
    expect(loginCookiesText({}) == "# Netscape HTTP Cookie File\n", "no cookie, only the header");

    auto kept = [](const QNetworkCookie & c) {
        return loginCookiesText({c}).count('\n') == 2;
    };

    QNetworkCookie noPath = cookie("n", "v", "example.com");
    noPath.setPath(QString());
    expect(loginCookiesText({noPath}).contains("example.com\tFALSE\t/\tFALSE\t0\tn\tv"), "an empty path is written as /");

    // Each cap passes at its limit and fails one byte over.
    expect(kept(cookie("n", "v", hostOf(4, 63))) && hostOf(4, 63).size() == loginMaxDomain, "a 255-byte domain is kept");
    expect(!kept(cookie("n", "v", "." + hostOf(4, 63))), "a domain cookie of 256 bytes with its dot is skipped");
    expect(kept(cookie("n", "v", "." + hostOf(3, 63) + "." + QString(62, 'a'))), "a domain cookie of 255 bytes with its dot is kept");
    QNetworkCookie path255 = cookie("n", "v", "example.com");
    path255.setPath("/" + QString(loginMaxPath - 1, 'p'));
    QNetworkCookie path256 = cookie("n", "v", "example.com");
    path256.setPath("/" + QString(loginMaxPath, 'p'));
    expect(kept(path255), "a 255-byte path is kept");
    expect(!kept(path256), "a 256-byte path is skipped");
    expect(kept(cookie(QByteArray(10, 'n'), QByteArray(loginMaxNameValue - 10, 'v'), "example.com")), "a name and value of exactly the budget are kept");
    expect(!kept(cookie(QByteArray(10, 'n'), QByteArray(loginMaxNameValue - 9, 'v'), "example.com")), "a name and value one byte over are skipped");

    // Control characters, empty parts and a non-host domain.
    expect(!kept(cookie("n", "a\tb", "example.com")), "a tab in a value is skipped");
    expect(!kept(cookie("n", "a\nb", "example.com")), "a newline in a value is skipped");
    QNetworkCookie tabPath = cookie("n", "v", "example.com");
    tabPath.setPath("/a\tb");
    expect(!kept(tabPath), "a tab in a path is skipped");
    expect(!kept(cookie("", "v", "example.com")), "an empty name is skipped");
    expect(!kept(cookie("n", "v", "")), "an empty domain is skipped");
    expect(!kept(cookie("n", "v", "a b.example")), "a domain with a space is skipped");
    expect(kept(cookie("n", "", "example.com")), "an empty value is kept");
    expect(kept(cookie("n", "v", "b\xc3\xbc" "cher.example")), "an IDN domain is kept as ACE");
    expect(loginCookiesText({cookie("n", "v", "b\xc3\xbc" "cher.example")}).contains("xn--bcher-kva.example"), "an IDN domain is written as ACE");
}

static void testDropped()
{
    QNetworkCookie noName("", "v");
    noName.setDomain("example.com");
    const QList<QNetworkCookie> jar = {cookie("a", "1", "example.com"), noName, cookie("b", "2", "bad domain"),
                                       cookie("c", QByteArray(loginMaxNameValue, 'x'), "example.com")};
    expect(loginCookiesDropped(jar) == 3, "counts the cookies the text leaves out");
    expect(loginCookiesText(jar).count('\n') == 2, "the text keeps the one counted as kept");
    expect(loginCookiesDropped({cookie("a", "1", "example.com")}) == 0, "a good cookie is not counted");
}

static bool moved(const char *start, const char *landed)
{
    return loginMovedHost(QUrl(QString::fromUtf8(start)), QUrl(QString::fromUtf8(landed)));
}

static void testMoved()
{
    expect(moved("https://example.com/login", "https://sso.example.com/home"), "another host has moved");
    expect(moved("https://www.example.com/", "https://www2.example.com/"), "only \"www.\" is dropped");
    expect(moved("https://example.com/", "https://example.org/"), "another domain has moved");
    expect(!moved("https://www.example.com/login", "https://example.com/home"), "a leading www. does not count");
    expect(!moved("https://example.com/", "https://WWW.Example.COM./a"), "case and a final dot do not count");
    expect(!moved("http://example.com/", "https://user@example.com:8443/a?b#c"), "scheme, port and user do not count");
    expect(!moved("https://b\xc3\xbc" "cher.de/", "https://xn--bcher-kva.de/"), "an IDN host equals its ACE form");
    expect(!moved("https://Example.com../", "https://example.com/"), "several final dots do not count");
    expect(!moved("https://example.com/", ""), "an empty landing is not a move");
    expect(!moved("", "https://example.com/"), "an empty start is not a move");
}

static QString fakeText(int id)
{
    switch (id) {
        case _LOGIN_MOVED:
            return "moved %s";
        case _LOGIN_DROPPED:
            return "dropped %d";
        case _LOGIN_COOKIES:
            return "kept %d";
        case _LOGIN_NO_COOKIES:
            return "none";
        default:
            return "?";
    }
}

// Returns the notice texts for a jar of GOOD fitting and BAD unfit cookies, and an engine result of KEPT and LOST.
static QStringList notices(const char *landed, int good, int bad, int kept, int lost, QList<bool> *warnings = nullptr)
{
    QList<QNetworkCookie> jar;

    for (int i = 0; i < good + bad; i++) {
        jar << cookie(QByteArray::number(i), "1", i < good ? "example.com" : "bad domain");
    }

    LoginBundleResult r;
    r.ok = true;
    r.cookies = kept;
    r.dropped = lost;
    QStringList texts;

    for (const LoginNotice &n : loginNotices(QUrl("https://example.com/login"), landed, jar, r, fakeText)) {
        texts << n.text;

        if (warnings != nullptr) {
            warnings->append(n.warning);
        }
    }

    return texts;
}

static void testNotices()
{
    QList<bool> warnings;
    expect(notices("https://sso.example.org/home", 3, 0, 3, 2, &warnings)
           == QStringList({"moved https://sso.example.org/home", "dropped 2", "kept 3"}),
           "moved, dropped, then the count, in WinHTTrack's order");
    expect(warnings == QList<bool>({true, false, false}), "only the move is a warning");
    expect(notices("https://www.example.com/home", 5, 0, 5, 0) == QStringList({"kept 5"}), "a plain login says the count");
    expect(notices("https://example.com/", 0, 0, 0, 0) == QStringList({"none"}), "no cookie says so");
    expect(notices("https://example.com/", 2, 3, 2, 0) == QStringList({"dropped 3", "kept 2"}), "counts the cookies the text leaves out");
    expect(notices("https://example.com/", 1, 3, 0, 4) == QStringList({"dropped 7", "none"}), "adds both drops, all dropped says both");
}

static void testUpsert()
{
    QList<LoginBundle> l;
    LoginBundle a;
    a.name = "a.example";
    a.paste = "one";
    LoginBundle b;
    b.name = "b.example";
    LoginBundle a2 = a;
    a2.paste = "two";

    upsertLogin(l, a);
    upsertLogin(l, b);
    expect(l.size() == 2, "two names make two logins");
    upsertLogin(l, a2);
    expect(l.size() == 2, "the same name replaces");
    expect(l.value(0).paste == "two" && l.value(1).name == "b.example", "the replacement keeps its place");
}

static void testBundleDir()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "temp dir");
    const QString dir = tmp.path();
    expect(loginBundleDir(QString()).isEmpty(), "no project, no folder");
    expect(loginBundleDir(dir).isEmpty(), "an empty project holds no bundle");

    QDir().mkpath(dir + "/x.hts");
    expect(loginBundleDir(dir).isEmpty(), "a folder named x.hts is not a bundle");

    const auto write = [&dir](const QString & name, const QByteArray & text) {
        QFile f(dir + "/" + name);
        return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
    };
    expect(write("notes.txt", "# HTTrack bundle 1\n"), "write a stray file");
    expect(loginBundleDir(dir).isEmpty(), "a file without the .hts name is not a bundle");
    // A custom mirror structure can save a downloaded page as page.hts in the project folder.
    expect(write("page.hts", "<html>\n"), "write a mirrored page.hts");
    expect(loginBundleDir(dir).isEmpty() && loginBundleFiles(dir).isEmpty(), "a page.hts is not a bundle");
    QDir().mkpath(dir + "/hts-bundles");
    expect(write("hts-bundles/old.hts", "# HTTrack bundle 1\n"), "write a bundle in a subfolder");
    expect(loginBundleDir(dir).isEmpty(), "a bundle in a subfolder is not read");

    expect(write("example.com.hts", "# HTTrack bundle 1\ncookies\n"), "write a bundle file, as WinHTTrack does");
    expect(loginBundleDir(dir) == dir, "the project folder with a bundle is passed");
    expect(loginBundleFiles(dir) == QStringList("example.com.hts"), "only the bundle is listed");

    expect(write("empty.hts", "") && write("short.hts", "# HTTrack bund"), "write an empty and a truncated *.hts");
    expect(loginBundleFiles(dir) == QStringList("example.com.hts"), "an empty or truncated *.hts is not a bundle");
    expect(write("UPPER.HTS", "# HTTrack bundle 1\ncookies\n"), "write a bundle with an upper-case name");
    // The engine opens "UPPER.hts", which finds this file only on a disk that ignores case.
    const QStringList listed = loginBundleFiles(dir);
    const QSet<QString> upper = QFileInfo::exists(dir + "/UPPER.hts") ? QSet<QString>({"UPPER.HTS", "example.com.hts"})
                                : QSet<QString>({"example.com.hts"});
    expect(QSet<QString>(listed.begin(), listed.end()) == upper, "an upper-case *.HTS is listed when the engine can open it");
    QFile::remove(dir + "/UPPER.HTS");
    expect(write("my site.hts", "# HTTrack bundle 1\ncookies\n"), "write a bundle with a name the engine refuses");
    expect(loginBundleFiles(dir) == QStringList("example.com.hts"), "a name the engine refuses is not listed");
    expect(write("bom.hts", "\xEF\xBB\xBF# HTTrack bundle 1\ncookies\n"), "write a bundle that starts with a BOM");
    expect(loginBundleFiles(dir) == QStringList({"bom.hts", "example.com.hts"}), "a bundle after a BOM is listed");
#ifndef Q_OS_WIN
    // Windows has no way to take read access away through permissions.
    expect(write("locked.hts", "# HTTrack bundle 1\ncookies\n")
           && QFile::setPermissions(dir + "/locked.hts", QFileDevice::Permissions())
           && !QFile(dir + "/locked.hts").open(QIODevice::ReadOnly), "write a bundle nobody can read");
    expect(loginBundleFiles(dir) == QStringList({"bom.hts", "example.com.hts", "locked.hts"}),
           "a bundle nobody can read is listed, so Clear deletes it");
#endif
}

static void testHeldFor()
{
    expect(loginsHeldFor("/A/site", "/A/site"), "the same folder keeps the logins");
    expect(loginsHeldFor("/A/site", "/A//site/"), "a different spelling of the folder keeps the logins");
    expect(!loginsHeldFor("/A/site", "/B/site"), "a new base folder with the same name drops the logins");
    expect(!loginsHeldFor("/A/site", "/A/other"), "a new name drops the logins");
    expect(!loginsHeldFor("", "/A/site"), "logins held for nothing are dropped");
    expect(!loginsHeldFor("/A/site", ""), "no open project drops the logins");
    expect(!loginsHeldFor("/A/site", "/A/link/../site"), "a .. that may cross a symlink drops the logins");
    expect(!loginsHeldFor("/A/link/../site", "/A/site"), "logins held through a .. are dropped");
    expect(!loginsHeldFor("", ""), "nothing matches nothing");
}

static void testEngine()
{
    hts_init();

    LoginBundle b;
    b.url = "https://www.example.com/account";
    b.agent = "TestAgent/1.0";
    b.hosts = "www.example.com,sso.example.org";
    b.paste = loginCookiesText({cookie("sid", "abc", "www.example.com"), cookie("idp", "1", "sso.example.org")});

    const LoginBundleResult r = loginBundleCheck(b);
    expect(r.ok, "the engine accepts a login");
    expect(r.name == "example.com", "the bundle is named by registrable domain");
    expect(r.url.startsWith("https://www.example.com/account") && r.url.contains("#httrack-bundle=example.com"), "the address carries the suffix");
    expect(r.cookies == 2 && r.dropped == 0, "the engine counts the cookies it keeps");

    LoginBundle empty = b;
    empty.paste = loginCookiesText({});
    // A full jar makes the engine leave some cookies out.
    LoginBundle full = b;
    QList<QNetworkCookie> many;

    for (int i = 0; i < 1000; i++) {
        many << cookie("n" + QByteArray::number(i), "1", "sso.example.org");
    }

    full.paste = loginCookiesText(many);
    const LoginBundleResult fr = loginBundleCheck(full);
    expect(fr.ok && fr.dropped > 0 && fr.dropped + fr.cookies == 1000, "the engine counts the cookies it leaves out");
    const QList<LoginNotice> shown = loginNotices(QUrl(b.url), b.url, many, fr, fakeText);
    expect(!shown.isEmpty() && shown[0].text == "dropped " + QString::number(fr.dropped), "the engine's drops are shown");

    const LoginBundleResult er = loginBundleCheck(empty);
    expect(er.ok, "a login with no cookie is kept");
    expect(er.cookies == 0, "a login with no cookie counts none");

    // Control: the check must be able to fail.
    LoginBundle bad = b;
    bad.url = "not a url";
    const LoginBundleResult br = loginBundleCheck(bad);
    expect(!br.ok, "the engine refuses a bad address");
    expect(!br.error.isEmpty(), "a refusal says why");
    QStringList errs;
    errs << br.error;
    QTemporaryDir tmpErr;
    expect(loginWriteBundles({bad}, tmpErr.path()) == errs, "the write returns the engine's error text");

    // A check writes nothing, and a write does.
    QTemporaryDir tmp;
    const QString dir = tmp.path() + "/project";
    expect(tmp.isValid(), "temp dir");
    expect(!QDir(dir).exists(), "a check leaves no folder");
    expect(loginWriteBundles({b}, dir).isEmpty(), "the write succeeds");
    expect(QFile::exists(dir + "/example.com.hts"), "the write makes the bundle file");
    QFile written(dir + "/example.com.hts");
    expect(written.open(QIODevice::ReadOnly), "the bundle file opens");
    const QByteArray content = written.readAll();
    expect(content.contains("www.example.com") && content.contains("sso.example.org") && content.contains("TestAgent/1.0"), "the bundle holds the hosts and the agent");
    expect(loginBundleDir(dir) == dir, "the project folder then counts as holding a bundle");
#ifndef Q_OS_WIN
    expect(isPrivate(dir + "/example.com.hts"), "the bundle is private");
    // The project folder is the mirror root, so a new bundle leaves its mode alone.
    const QFileDevice::Permissions open = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
                                          | QFileDevice::ReadOther | QFileDevice::ExeOther;
    expect(QFile::setPermissions(dir, open) && loginWriteBundles({b}, dir).isEmpty(), "a second write succeeds");
    expect((QFileInfo(dir).permissions() & ~(QFileDevice::ReadUser | QFileDevice::WriteUser | QFileDevice::ExeUser)) == open,
           "the project folder keeps its mode");
    expect(isPrivate(dir + "/example.com.hts"), "the rewritten bundle is private");
#endif

    QTemporaryDir tmp2;
    expect(loginWriteBundles({bad}, tmp2.path()).size() == 1, "a refused login is reported");
    expect(loginBundleDir(tmp2.path()).isEmpty(), "a refused login leaves no bundle");

#ifndef Q_OS_WIN
    const QString elsewhere = tmp2.path() + "/elsewhere";
    expect(QDir().mkpath(elsewhere) && QFile::setPermissions(elsewhere, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                                                            | QFileDevice::ExeOwner | QFileDevice::ReadOther | QFileDevice::ExeOther),
           "a shared folder");
    const QFileDevice::Permissions shared = QFileInfo(elsewhere).permissions();
    expect(QFile::link(elsewhere, tmp2.path() + "/linked"), "project folder link");
    expect(loginWriteBundles({b}, tmp2.path() + "/linked").isEmpty(), "a linked bundle folder is followed");
    expect(isPrivate(elsewhere + "/example.com.hts"), "the bundle there is private");
    expect(QFileInfo(elsewhere).permissions() == shared, "the linked folder keeps its mode");
#endif
}

static QStringList names(const QList<LoginBundle> &logins)
{
    QStringList n;

    for (const LoginBundle &b : logins) {
        n << b.name;
    }

    return n;
}

// Returns the names taken from a fresh held list of example.org, example.co and example.com; KEPT gets the rest.
static QStringList taken(const QString &urls, const QString &listFile, QString *error, QStringList *kept = nullptr)
{
    LoginBundle a, b, c;
    a.name = "example.org";
    b.name = "example.co";
    c.name = "example.com";
    QList<LoginBundle> held = {a, b, c};
    const QStringList used = names(takeLoginsInUse(held, urls, listFile, error));

    if (kept != nullptr) {
        *kept = names(held);
    }

    return used;
}

static void testDropSuffixes()
{
    const QString box = "a.com/#httrack-bundle=a.com\nb.com/#httrack-bundle=a.com2 c.com/#httrack-bundle=c.com";
    expect(loginDropBundleSuffixes(box, {"a.com", "c.com"}) == "a.com/\nb.com/#httrack-bundle=a.com2 c.com/",
           "only an exactly named bundle loses its suffix");
    expect(loginDropBundleSuffixes("a.com/#HTTRACK-BUNDLE=a.com", {"a.com"}) == "a.com/", "the suffix goes in any case");
    expect(loginDropBundleSuffixes("A.com/#httrack-bundle=A.com", {"a.com"}) == "A.com/#httrack-bundle=A.com",
           "a bundle name is matched in its case");
    expect(loginDropBundleSuffixes(box, {}) == box, "no name keeps the box");

    QTemporaryDir tmp;
    const QString list = tmp.filePath("list.txt");
    QFile f(list);
    const QByteArray kept = "https://caf\xc3\xa9.org/\xff\r\nhttps://b.com/#httrack-bundle=b.com\r\n";
    expect(f.open(QIODevice::WriteOnly) && f.write("https://caf\xc3\xa9.a.com/\xff#httrack-bundle=a.com\r\n" + kept
            + "b.com/a#httrack-bundle=a.com\nc.com/\na.com/#httrack-bundle=a.com")
           > 0 && f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup),
           "write a list file");
    f.close();
    expect(dropListBundleSuffixes(list, {"a.com"}), "drop the suffix from the list file");
    expect(f.open(QIODevice::ReadOnly) && f.readAll() == "https://caf\xc3\xa9.a.com/\xff\r\n" + kept + "b.com/a\nc.com/\na.com/",
           "only the suffix goes, and the other bytes stay");
    f.close();
#ifndef Q_OS_WIN
    expect(f.permissions() == (QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup
                               | QFileDevice::ReadUser | QFileDevice::WriteUser), "the list file keeps its permissions");
    expect(QFile::link(list, tmp.filePath("link.txt")) && !dropListBundleSuffixes(tmp.filePath("link.txt"), {"b.com"}),
           "a linked list file is refused");
    expect(dropListBundleSuffixes(tmp.filePath("link.txt"), {"c.com"}), "a linked list file with nothing to drop is fine");
    expect(f.open(QIODevice::ReadOnly) && f.readAll().contains("#httrack-bundle=b.com"), "the link's target stays");
    f.close();
    const QString lockedDir = tmp.filePath("locked");
    const QString locked = lockedDir + "/list.txt";
    QFile lf(locked);
    expect(QDir().mkpath(lockedDir) && lf.open(QIODevice::WriteOnly) && lf.write("a.com/#httrack-bundle=a.com\n") > 0,
           "write a list file in a folder");
    lf.close();
    expect(QFile::setPermissions(lockedDir, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "the folder is read-only");

    if (!QFileInfo(lockedDir).isWritable()) { // root writes anyway
        expect(!dropListBundleSuffixes(locked, {"a.com"}), "a list file in a read-only folder is refused");
    }

    QFile::setPermissions(lockedDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
#endif
    expect(dropListBundleSuffixes(tmp.filePath("none.txt"), {"a.com"}) && !QFile::exists(tmp.filePath("none.txt")),
           "a missing list file is left missing");
}

static void testInUse()
{
    hts_init();

    const QString urlA = "https://www.example.com/#httrack-bundle=example.com";
    const QString urlB = "https://www.example.org/#httrack-bundle=example.org";
    QString error;
    QStringList kept;

    expect(taken(urlA, "", &error, &kept) == QStringList({"example.com"}), "a login the box names is taken");
    expect(kept == QStringList({"example.org", "example.co"}), "a login the box does not name stays held");
    expect(error.isEmpty(), "a used login is no error");
    expect(taken("https://www.example.com/", "", &error, &kept).isEmpty() && kept.size() == 3,
           "a login the box no longer names stays held, unwritten");
    expect(error.isEmpty(), "an unused login is no error");
    expect(taken(urlA + "\n" + urlB, "", &error, &kept) == QStringList({"example.org", "example.com"})
           && kept == QStringList({"example.co"}),
           "logins on several lines are taken in held order");

    QTemporaryDir tmp;
    const QString list = tmp.path() + "/urls.txt";
    QFile f(list);
    expect(f.open(QIODevice::WriteOnly) && f.write(urlB.toUtf8() + "\n") > 0, "write the list file");
    f.close();
    expect(taken("https://www.example.com/", list, &error) == QStringList({"example.org"}),
           "a login the -%L file names is taken");
    expect(taken(urlA, tmp.path() + "/missing.txt", &error) == QStringList({"example.com"}) && error.isEmpty(),
           "a missing -%L file names no login and is no error");
    expect(taken(urlA, tmp.path(), &error) == QStringList({"example.com"}) && error.isEmpty(),
           "a -%L folder names no login and is no error");

    expect(taken(urlA + " -O /tmp", "", &error, &kept).isEmpty() && kept.size() == 3,
           "addresses the crawl refuses take nothing and keep every login held");
    expect(error.contains("option"), "a refusal gives the engine's reason");

#ifndef Q_OS_WIN
    const QString locked = tmp.path() + "/locked.txt";
    QFile::copy(list, locked);
    QFile::setPermissions(locked, QFileDevice::Permissions());
    expect(QFile(locked).open(QIODevice::ReadOnly) || taken(urlA, locked, &error) == QStringList({"example.com"}),
           "an unreadable -%L file names no login");
    expect(error.isEmpty(), "an unreadable -%L file is no error");
    const QString fifo = tmp.path() + "/fifo";
    expect(mkfifo(QFile::encodeName(fifo).constData(), 0600) == 0, "make a fifo");
    expect(taken(urlA, fifo, &error) == QStringList({"example.com"}), "a -%L fifo is not opened, so nothing blocks");
#endif

    QList<LoginBundle> none;
    expect(takeLoginsInUse(none, "-O", "", &error).isEmpty() && error.isEmpty(), "no held login never meets a refusal");
}

static QByteArray bundleText(const QString &file)
{
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

static void testRewrite()
{
    hts_init();

    QTemporaryDir tmp;
    const QString dir = tmp.path();
    const QString file = dir + "/example.com.hts";
    LoginBundle b;
    b.url = "https://www.example.com/account";
    b.agent = "OldAgent/1.0";
    b.hosts = "www.example.com,accounts.example.org";
    b.paste = loginCookiesText({cookie("sid", "old", "www.example.com"), cookie("sso", "old", "accounts.example.org")});
    expect(loginWriteBundles({b}, dir).isEmpty(), "write the first login");
    expect(!bundleText(file).contains("\nlogin "), "a first login has no login line");

    // The new login went through no SSO host, so only the old scope covers it.
    b.agent = "NewAgent/2.0";
    b.hosts = "www.example.com";
    b.paste = loginCookiesText({cookie("sid", "new", "www.example.com")});
    LoginBundleResult r = loginRewriteBundle(b, "https://www.example.com/signin?next=/x", dir, "example.com");
    expect(r.ok && r.name == "example.com" && r.note.isEmpty(), "a re-login updates its bundle");
    QByteArray text = bundleText(file);
    expect(text.contains("NewAgent/2.0") && text.contains("\tnew") && !text.contains("OldAgent")
           && !text.contains("\told"), "the update replaces the cookies and the agent");
    expect(text.contains("scope example.org"), "the update keeps the old scope");
    expect(text.contains("login https://www.example.com/signin") && !text.contains("next="),
           "the login line is written, without its query");

    b.agent = "ThirdAgent/3.0";
    r = loginRewriteBundle(b, "", dir, "example.com");
    text = bundleText(file);
    expect(r.ok && text.contains("ThirdAgent/3.0") && text.contains("login https://www.example.com/signin"),
           "an empty login keeps the old login line");

    // Each refusal must leave the folder byte for byte as it was.
    const QByteArray before = bundleText(file);
    const QStringList files = QDir(dir).entryList(QDir::Files);
    LoginBundle bad = b;
    bad.agent = "BadAgent/0";
    bad.url = "not a url";
    r = loginRewriteBundle(bad, "", dir, "example.com");
    expect(!r.ok && !r.error.isEmpty() && r.name.isEmpty(), "the engine's refusal is passed on");
    expect(bundleText(file) == before && QDir(dir).entryList(QDir::Files) == files, "a refused address writes nothing");
    bad.url = b.url;
    r = loginRewriteBundle(bad, "", dir, "../example.com");
    expect(!r.ok && bundleText(file) == before && QDir(dir).entryList(QDir::Files) == files,
           "a bad name is refused and writes nothing");
    r = loginRewriteBundle(bad, "https://user:pw@www.example.com/signin", dir, "example.com");
    expect(!r.ok && bundleText(file) == before && QDir(dir).entryList(QDir::Files) == files,
           "a login line with a password is refused and writes nothing");
    r = loginRewriteBundle(bad, "", dir, "");
    expect(!r.ok && QDir(dir).entryList(QDir::Files) == files, "an empty name is refused and writes nothing");

    // The name, not the address, picks the file.
    r = loginRewriteBundle(bad, "", dir, "fresh.example");
    expect(r.ok && r.name == "fresh.example" && bundleText(dir + "/fresh.example.hts").contains("BadAgent")
           && bundleText(file) == before, "the name picks the file");

    // A host such as localhost has no scope line, so the engine replaces the file and says why.
    LoginBundle local;
    local.url = "http://localhost:8080/";
    local.paste = loginCookiesText({cookie("sid", "old", "localhost")});
    expect(loginWriteBundles({local}, dir).isEmpty(), "write a localhost login");
    r = loginRewriteBundle(local, "", dir, "localhost");
    expect(r.ok && !r.note.isEmpty(), "the engine's note is passed on");
}

static void testDropCookies()
{
    expect(loginCookieKeys("cookies\nurl https://a.test/\n#HttpOnly_.Login.TEST\tTRUE\t/\tFALSE\t0\ts\tv\n"
                           "# a.test\tFALSE\t/\tFALSE\t0\tc\tv\nb.test:8080\tFALSE\t/p\tFALSE\t0\tc\tv\n"
                           "B\xc3\xbc" "cher.test\tFALSE\t/\tFALSE\t0\ti\tv\n\tnone.test\tFALSE\t/\tFALSE\t0\tc\tv\n"
                           "[::ABCD]:8080\tFALSE\t/\tFALSE\t0\tv6\tv\n")
           == QStringList({"login.test\t/\ts", "b.test\t/p\tc", "xn--bcher-kva.test\t/\ti", "::abcd\t/\tv6"}),
           "a cookie is its domain as the engine stores it, its path and its name");
    // Qt's UTS46 mapping turns these hosts into another ASCII domain than the engine's, so they get no key.
    expect(loginCookieKeys("\xef\xbd\x85xample.com\tFALSE\t/\tFALSE\t0\tw\tv\n"
                           "exam\xc2\xadple.com\tFALSE\t/\tFALSE\t0\ts\tv\n"
                           "\xc3\x9c" "ber.test\tFALSE\t/\tFALSE\t0\tu\tv\n").isEmpty(),
           "a host that UTS46 maps to another one has no key");
    // As the engine reads them, an eighth field must be HttpOnly, and a cookie needs a name.
    expect(loginCookieKeys("a.test\tFALSE\t/\tFALSE\t0\th\tv\tHttpOnly\na.test\tFALSE\t/\tFALSE\t0\tx\tv\tx\n"
                           "a.test\tFALSE\t/\tFALSE\t0\tl\tv\thttponly\n"
                           "a.test\tFALSE\t/\tFALSE\t0\tn\tv\tHttpOnly\tx\na.test\tFALSE\t/\tFALSE\t0\t\tv\n")
           == QStringList("a.test\t/\th"), "only the lines the engine loads have a key");

    // The login held these cookies. Every other line stays, even on a parent or a sibling of the login's host.
    const QStringList keys = loginCookieKeys("a.example.co.uk\tFALSE\t/\tFALSE\t0\tsid\t1\n"
                             ".WWW.Example.COM\tTRUE\t/\tFALSE\t0\tauth\t2\n"
                             "192.168.1.1\tFALSE\t/\tFALSE\t0\tip\t3\n"
                             "b\xc3\xbc" "cher.example\tFALSE\t/\tFALSE\t0\tidn\t4\n");
    const QByteArray kept = "# Netscape HTTP Cookie File\r\n"
                            "co.uk\tTRUE\t/\tFALSE\t0\tsid\t5\n"
                            "example.co.uk\tFALSE\t/\tFALSE\t0\tsid\t5\n"
                            "b.example.co.uk\tFALSE\t/\tFALSE\t0\tsid\t5\n"
                            "example.com\tTRUE\t/\tFALSE\t0\tauth\t6\n"
                            "com\tTRUE\t/\tFALSE\t0\tauth\t6\n"
                            "badwww.example.com\tTRUE\t/\tFALSE\t0\tauth\t6\n"
                            "www.example.com\tFALSE\t/other\tFALSE\t0\tauth\t6\n"
                            "www.example.com\tFALSE\t/\tFALSE\t0\tAuth\t6\n"
                            "168.1.1\tFALSE\t/\tFALSE\t0\tip\t7\n"
                            "1.1\tTRUE\t/\tFALSE\t0\tip\t7\n"
                            "\ta.example.co.uk\tFALSE\t/\tFALSE\t0\tsid\t8\n"
                            "other.org\tFALSE\t/\tFALSE\t0\tkeep\t\xff\xfe\x80 \r\n";
    QTemporaryDir tmp;
    const QString file = tmp.filePath("cookies.txt");
    QFile f(file);
    expect(f.open(QIODevice::WriteOnly) && f.write(kept.left(kept.indexOf('\n') + 1)
            + "a.example.co.uk\tFALSE\t/\tFALSE\t0\tsid\tnew\r\n"
            + kept.mid(kept.indexOf('\n') + 1)
            + "#HttpOnly_www.example.com\tTRUE\t/\tTRUE\t9\tauth\tnew\n"
            + "www.example.com\tFALSE\t/\tFALSE\t0\tauth\tcrlf\tHttpOnly\r\n"
            + ".192.168.1.1\tFALSE\t/\tFALSE\t0\tip\tnew\n"
            + "xn--bcher-kva.example\tFALSE\t/\tFALSE\t0\tidn\tnew\n"
            + "last.org\tFALSE\t/\tFALSE\t0\tkeep\tno-newline") > 0, "write a cookies.txt");
    f.close();
    expect(dropLoginCookies(file, keys), "drop the login's cookies");
    expect(f.open(QIODevice::ReadOnly), "read the cookies.txt back");
    expect(f.readAll() == kept + "last.org\tFALSE\t/\tFALSE\t0\tkeep\tno-newline",
           "only the login's own cookies go, whatever their value, and the other lines stay byte for byte");
    f.close();
#ifndef Q_OS_WIN
    expect(isPrivate(file), "the rewritten cookies.txt is owner-only");
#endif
    expect(dropLoginCookies(tmp.filePath("none.txt"), keys) && !QFile::exists(tmp.filePath("none.txt")),
           "a missing cookies.txt is left missing");
#ifndef Q_OS_WIN
    expect(QFile::link(file, tmp.filePath("link.txt"))
           && !dropLoginCookies(tmp.filePath("link.txt"), loginCookieKeys("other.org\tFALSE\t/\tFALSE\t0\tkeep\tv")),
           "a linked cookies.txt is refused");
#endif
}

static void testForgetFiles()
{
    QTemporaryDir tmp;
    const QString dir = tmp.path();
    const QByteArray old = "a.test\tFALSE\t/\tFALSE\t0\tsid\told\n";
    const QByteArray fresh = "a.test\tFALSE\t/\tFALSE\t0\tsid\tnew\n";
    const QByteArray other = "b.test\tFALSE\t/\tFALSE\t0\tkeep\tv\n";
    QDir().mkpath(dir + "/hts-cache");
    const QList<QPair<QString, QByteArray>> files = {
        {"old.hts", "# HTTrack bundle 1\ncookies\na.test\tFALSE\t/\tFALSE\t0\tgone\tx\n"},
        {"new.hts", "# HTTrack bundle 1\ncookies\n" + fresh},
        {"cookies.txt", old + other},
        {"hts-cache/cookies.txt", fresh + "a.test\tFALSE\t/\tFALSE\t0\tgone\tx\n" + other},
    };

    for (const auto &f : files) {
        QFile out(dir + "/" + f.first);
        expect(out.open(QIODevice::WriteOnly) && out.write(f.second) == f.second.size(), "write a login file");
    }

    const QSet<QString> cleared = {"old.hts"};
    expect(forgetLoginFiles(dir, QStringList(), &cleared).isEmpty(), "forget the cleared login");
    expect(!QFile::exists(dir + "/old.hts") && QFile::exists(dir + "/new.hts"),
           "only the cleared bundle goes");
    // The server may change the value after the crawl loaded the new login.
    expect(bundleText(dir + "/cookies.txt") == old + other, "a loaded bundle's cookie stays with another value");
    expect(bundleText(dir + "/hts-cache/cookies.txt") == fresh + other, "a loaded bundle's cookie stays");

    expect(forgetLoginFiles(dir, QStringList(), &cleared, {"new.hts"}).isEmpty(), "forget with an unloaded login");
    expect(QFile::exists(dir + "/new.hts"), "the unloaded bundle stays");
    expect(bundleText(dir + "/cookies.txt") == other && bundleText(dir + "/hts-cache/cookies.txt") == other,
           "an unloaded bundle's cookie goes");

    // The crawl reloads a cleared bundle too, so the jar may hold its value of a cookie a kept bundle shares.
    const QByteArray mine = "a.test\tFALSE\t/\tFALSE\t0\tmine\tv\n";
    const QList<QPair<QString, QByteArray>> shared = {
        {"old.hts", "# HTTrack bundle 1\ncookies\n" + old},
        {"cookies.txt", old + mine + other},
    };

    for (const auto &f : shared) {
        QFile out(dir + "/" + f.first);
        expect(out.open(QIODevice::WriteOnly) && out.write(f.second) == f.second.size(), "write a shared login file");
    }

    {
        QFile out(dir + "/new.hts");
        expect(out.open(QIODevice::Append) && out.write(mine) == mine.size(), "the kept bundle gets a cookie of its own");
    }

    expect(forgetLoginFiles(dir, QStringList(), &cleared).isEmpty(), "forget a login that shares a cookie");
    expect(bundleText(dir + "/cookies.txt") == mine + other,
           "a cookie of a cleared bundle goes, though a kept bundle has it too");
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    QFile upper(dir + "/Up.HTS");
    expect(upper.open(QIODevice::WriteOnly) && upper.write("# HTTrack bundle 1\n") > 0, "write a bundle in upper case");
    upper.close();
    const QSet<QString> lower = {"up.hts"};
    expect(forgetLoginFiles(dir, QStringList(), &lower).isEmpty() && !upper.exists(),
           "a cleared bundle goes whatever the case of its name");
#endif
}

static void testNamesFor()
{
    const QSet<QString> names = {"site.hts", "Site.HTS", "other.hts"};
    expect(loginBundleNamesFor(names, "site.hts", false) == QSet<QString>({"site.hts"}), "a name matches in its case");
    expect(loginBundleNamesFor(names, "SITE.hts", true) == QSet<QString>({"site.hts", "Site.HTS"}),
           "a disk that ignores case matches every case");
    expect(loginBundleNamesFor(names, "none.hts", true).isEmpty(), "an unknown name matches nothing");
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    expect(loginBundleNamesFor(names, "SITE.hts").size() == 2, "Windows and macOS ignore case");
#else
    expect(loginBundleNamesFor(names, "SITE.hts").isEmpty(), "other systems keep case");
#endif
}

int main()
{
    testSafeUrl();
    testPick();
    testPickAddress();
    testFindAddress();
    testHosts();
    testCookies();
    testDropped();
    testMoved();
    testNotices();
    testUpsert();
    testBundleDir();
    testHeldFor();
    testEngine();
    testInUse();
    testRewrite();
    testDropCookies();
    testForgetFiles();
    testNamesFor();
    testDropSuffixes();

    if (failures == 0) {
        std::printf("ok\n");
    }

    return failures ? 1 : 0;
}
