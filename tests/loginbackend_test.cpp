// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the host side of the browser login API against fake backends.
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMap>
#include <QTemporaryDir>
#include <QTimer>
#include <functional>
#include "loginbackend.h"
#include "check.h"

namespace
{
struct FakeSession {
    hts_browser_login_request r;
    QByteArray profile;
};

/// An in-process backend that records what the host does, and flags what the spec forbids.
struct Fake {
    uint32_t abi = HTS_BROWSER_LOGIN_ABI;
    QMap<hts_browser_login_id, FakeSession> open;
    hts_browser_login_id lastId = 0;
    QStringList log;
    QStringList violations;
    int inCallback = 0;
    bool pumpingNow = false;
    int losesCloses = 0;
    int closes = 0;
    QStringList texts;
    void *parent = nullptr;
    bool helpShown = false;
} fake;

void violation(const QString &what)
{
    fake.violations << what;
}

int32_t HTS_BL_CALL fakeAvailable(char *version, size_t size)
{
    qstrncpy(version, "fake 1.0", size);
    return 1;
}

hts_browser_login_id HTS_BL_CALL fakeOpen(const hts_browser_login_request *r, int32_t *result)
{
    FakeSession s = {*r, QByteArray(r->profile != nullptr ? r->profile : "")};
    fake.texts.clear();

    for (size_t i = 0; i < r->text_count; i++) {
        fake.texts << QString::fromUtf8(r->texts[i] != nullptr ? r->texts[i] : "(null)");
    }

    fake.parent = r->parent;
    fake.helpShown = r->on_help != nullptr;
    fake.open.insert(++fake.lastId, s);
    *result = HTS_BL_RESULT_OK;
    return fake.lastId;
}

/// Runs the end sequence of session ID, as a backend does from its message loop.
void endSession(hts_browser_login_id id, int32_t result, const QList<hts_browser_login_cookie> &cookies = {},
                const std::function<void()> &afterFinished = nullptr)
{
    if (!fake.open.contains(id)) {
        return;
    }

    const FakeSession s = fake.open.take(id);
    fake.inCallback++;
    s.r.on_page(s.r.ctx, "https://login.example:8443");
    s.r.on_page(s.r.ctx, "about:blank");
    s.r.on_info(s.r.ctx, "user-agent", "FakeAgent/1");
    s.r.on_info(s.r.ctx, "final-url", "https://login.example:8443/home");
    s.r.on_info(s.r.ctx, "window-size", "900x700");

    for (const hts_browser_login_cookie &c : cookies) {
        s.r.on_cookie(s.r.ctx, &c);
    }

    s.r.on_finished(s.r.ctx, id, result);

    if (afterFinished) {
        afterFinished();
    }

    fake.inCallback--;
}

void HTS_BL_CALL fakeClose(hts_browser_login_id id, int32_t mode)
{
    (void) mode;
    fake.closes++;

    if (fake.losesCloses > 0) {
        fake.losesCloses--;
        return;
    }

    QTimer::singleShot(0, [id]() {
        endSession(id, HTS_BL_RESULT_DISCARDED);
    });
}

/// Pumps the loop for a while, as a backend reading a profile does.
int32_t HTS_BL_CALL fakeCookies(const char *profile, int32_t, hts_browser_login_cookie_fn on_cookie, void *ctx)
{
    if (fake.inCallback > 0 || fake.pumpingNow) {
        violation("cookies() inside a callback or a pumping call");
        return HTS_BL_RESULT_BUSY;
    }

    fake.log << QString("cookies %1").arg(profile);
    fake.pumpingNow = true;
    QElapsedTimer clock;
    clock.start();

    while (clock.elapsed() < 300) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }

    fake.pumpingNow = false;
    hts_browser_login_cookie c = {};
    c.size = sizeof(c);
    c.expires = -1;
    c.name = "sid";
    c.value = "v";
    c.domain = "login.example";
    c.path = "/";
    c.host_only = 1;
    on_cookie(ctx, &c);
    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL fakeForget(const char *profile, int32_t mode, uint32_t)
{
    if (fake.inCallback > 0 || fake.pumpingNow) {
        violation("forget() inside a callback or a pumping call");
        return HTS_BL_RESULT_BUSY;
    }

    if (mode != HTS_BL_PROFILE_MEMORY) {
        violation("forget() of a profile that is not MEMORY");
    }

    for (const FakeSession &s : fake.open) {
        if (s.profile == profile) {
            violation("forget() with a window of the profile still open");
        }
    }

    fake.log << QString("forget %1").arg(profile);
    return HTS_BL_RESULT_OK;
}

hts_browser_login_api fakeTable = {sizeof(hts_browser_login_api), HTS_BROWSER_LOGIN_ABI, fakeAvailable, fakeOpen,
                                   nullptr, fakeClose, fakeCookies, fakeForget
                                  };

const hts_browser_login_api *HTS_BL_CALL fakeGet(uint32_t abi)
{
    fakeTable.abi = fake.abi;
    return abi == HTS_BROWSER_LOGIN_ABI ? &fakeTable : nullptr;
}

const hts_browser_login_api *HTS_BL_CALL noTable(uint32_t)
{
    return nullptr;
}

/// Runs the loop until DONE holds or MS pass. Returns DONE.
bool waitFor(const std::function<bool()> &done, int ms = 3000)
{
    QElapsedTimer clock;
    clock.start();

    while (!done() && clock.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }

    return done();
}

QString readLog(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}
}

static void checkTable()
{
    hts_browser_login_api t = fakeTable;
    t.abi = HTS_BROWSER_LOGIN_ABI;
    expect(loginCheckTable(&t) == &t, "a full table of our ABI is taken, without run()");
    t.abi = HTS_BROWSER_LOGIN_ABI + 1;
    expect(loginCheckTable(&t) == nullptr, "a table of another ABI is refused");
    t.abi = HTS_BROWSER_LOGIN_ABI;
    t.size = HTS_BL_API_SIZE_1 - 1;
    expect(loginCheckTable(&t) == nullptr, "a table shorter than the ABI 1 size is refused");
    t.size = HTS_BL_API_SIZE_1 + 64;
    expect(loginCheckTable(&t) == &t, "a longer table from a newer backend is taken");
    t = fakeTable;
    t.abi = HTS_BROWSER_LOGIN_ABI;
    t.cookies = nullptr;
    expect(loginCheckTable(&t) == nullptr, "a table without an entry the host calls is refused");
    t = fakeTable;
    t.abi = HTS_BROWSER_LOGIN_ABI;
    t.open = nullptr;
    expect(loginCheckTable(&t) == nullptr, "a table without open() is refused");
    expect(loginCheckTable(nullptr) == nullptr, "no table is refused");

    BrowserLoginHost wrongAbi;
    fake.abi = HTS_BROWSER_LOGIN_ABI + 1;
    expect(!wrongAbi.pick(QString(), &fakeGet) && !wrongAbi.hasBackend(), "pick() refuses a table of another ABI");
    fake.abi = HTS_BROWSER_LOGIN_ABI;

    BrowserLoginHost none;
    expect(!none.pick(QString(), &noTable) && !none.pick(QString(), nullptr), "pick() without a table fails");
    int32_t result = HTS_BL_RESULT_NONE;
    expect(none.open(LoginWindowRequest(), &result) == 0 && result == HTS_BL_RESULT_NO_RUNTIME,
           "open() without a backend answers NO_RUNTIME");
    expect(!none.available(), "no backend is not available");
}

static void checkCookie()
{
    hts_browser_login_cookie c = {};
    c.size = HTS_BL_COOKIE_SIZE_1;
    c.name = "sid";
    c.value = "abc";
    c.domain = ".login.example";
    c.path = "/app";
    c.secure = 1;
    c.http_only = 1;
    c.host_only = 1;
    c.expires = 2000000000;
    c.same_site = HTS_BL_SAMESITE_LAX;
    QNetworkCookie q = loginCookieFrom(&c);
    expect(q.name() == "sid" && q.value() == "abc" && q.path() == "/app", "a cookie keeps its name, value and path");
    expect(q.domain() == "login.example", "a host-only cookie loses its leading dot");
    expect(q.isSecure() && q.isHttpOnly() && q.sameSitePolicy() == QNetworkCookie::SameSite::Lax,
           "a cookie keeps its Secure, HttpOnly and SameSite flags");
    expect(!q.isSessionCookie() && q.expirationDate().toSecsSinceEpoch() == 2000000000, "a cookie keeps its expiry");

    c.host_only = 0;
    c.domain = "example.org";
    c.expires = -1;
    q = loginCookieFrom(&c);
    expect(q.domain() == ".example.org" && q.isSessionCookie(), "a domain cookie gets a leading dot, -1 is a session");

    c.size = HTS_BL_COOKIE_SIZE_1 - 1;
    expect(loginCookieFrom(&c).name().isEmpty(), "a cookie below the ABI 1 size is skipped");
}

static hts_browser_login_cookie cookie(const char *name, const char *domain, int hostOnly, int httpOnly,
                                       uint32_t size = sizeof(hts_browser_login_cookie))
{
    hts_browser_login_cookie c = {};
    c.size = size;
    c.name = name;
    c.value = "v";
    c.domain = domain;
    c.path = "/";
    c.expires = -1;
    c.host_only = hostOnly;
    c.http_only = httpOnly;
    return c;
}

static void checkSession(QWidget *parent, const QString &project)
{
    BrowserLoginHost host;
    expect(host.pick(QString(), &fakeGet), "the in-process table is picked");
    QString version;
    expect(host.available(&version) && version == "fake 1.0", "available() gives the runtime version");

    bool finishedRan = false;
    LoginSessionEnd end;
    LoginWindowRequest r;
    r.parent = parent;
    r.url = QUrl("https://login.example:8443/login");
    r.project = project;
    r.texts = QStringList({"Title", "", "Done"});
    r.onFinished = [&](const LoginSessionEnd & e) {
        finishedRan = true;
        end = e;
    };

    int32_t result = HTS_BL_RESULT_NONE;
    const hts_browser_login_id id = host.open(r, &result);
    expect(id != 0 && host.isOpen(id), "open() gives an id");
    expect(fake.open.value(id).profile == QDir::cleanPath(QDir(project).absolutePath()).toUtf8(),
           "the project's windows share a profile named after its folder");
    expect(fake.open.value(id).r.profile_mode == HTS_BL_PROFILE_MEMORY, "the profile stays in memory");
    expect(fake.parent == reinterpret_cast<void *>(parent->window()->winId()), "the backend gets the native parent window");
    expect(fake.texts == QStringList({"Title", "(null)", "Done"}), "the texts go in order, an empty one as NULL");
    expect(!fake.helpShown, "no Help callback hides the Help button");

    bool earlyDelivery = true;
    endSession(id, HTS_BL_RESULT_DONE_BUTTON,
    {cookie("sid", "login.example", 1, 1), cookie("pref", "example.org", 0, 0), cookie("short", "x.example", 1, 0, 8)},
    [&]() {
        earlyDelivery = finishedRan;
    });
    expect(!earlyDelivery, "the host's end runs after on_finished returned, never inside it");
    expect(!host.isOpen(id), "the window counts as closed once on_finished ran");
    expect(waitFor([&]() {
        return finishedRan;
    }), "the end is delivered from the event loop");
    expect(end.done() && end.cookies.size() == 2, "Done keeps the cookies, without one below the ABI 1 size");
    expect(end.userAgent == "FakeAgent/1" && end.finalUrl == QUrl("https://login.example:8443/home"),
           "the window's User-Agent and last page are kept");
    expect(end.sites == QList<QUrl>({QUrl("https://login.example:8443")}), "only web sites are kept");
    const LoginBundle b = end.login("https://login.example/");
    expect(b.agent == "FakeAgent/1" && b.hosts == "login.example,example.org",
           "the login lists the sites, then the cookie domains");
    expect(b.paste.contains("#HttpOnly_login.example\tFALSE") && b.paste.contains(".example.org\tTRUE"),
           "the cookies file marks HttpOnly and domain cookies");

    expect(host.finish(3000) && fake.log.contains("forget " + QDir::cleanPath(QDir(project).absolutePath())),
           "finish() forgets every profile used");
    expect(!host.hasBackend(), "finish() drops the backend");
}

static void checkPrivateProfile(const QString &dir)
{
    BrowserLoginHost host;
    host.pick(QString(), &fakeGet);
    fake.log.clear();
    const hts_browser_login_id a = host.open(LoginWindowRequest());
    LoginWindowRequest r;
    r.project = dir + "/../escape";
    const hts_browser_login_id b = host.open(r);
    const QByteArray pa = fake.open.value(a).profile;
    const QByteArray pb = fake.open.value(b).profile;
    expect(!pa.isEmpty() && !pb.isEmpty() && pa != pb,
           "a window without a usable project gets a profile of its own, never the backend's shared one");
    endSession(a, HTS_BL_RESULT_DONE_BUTTON);
    expect(waitFor([&]() {
        return fake.log.contains("forget " + QString::fromUtf8(pa));
    }), "a window's own profile is dropped when it ends");
    host.finish(3000);
    expect(fake.log.contains("forget " + QString::fromUtf8(pb)), "finish() drops the other window's own profile");
}

static void checkClearAndHelp(const QString &project)
{
    BrowserLoginHost host;
    host.pick(QString(), &fakeGet);
    bool help = false;
    QList<QNetworkCookie> cleared;
    bool clearedEarly = true;
    LoginWindowRequest r;
    r.project = project;
    r.onHelp = [&]() {
        help = true;
    };
    r.onClear = [&](const QList<QNetworkCookie> &c) {
        cleared = c;
    };
    const hts_browser_login_id id = host.open(r);
    expect(fake.helpShown, "a Help callback shows the Help button");
    const FakeSession s = fake.open.value(id);
    const hts_browser_login_cookie c1 = cookie("sid", "login.example", 1, 1);
    const hts_browser_login_cookie *list[] = {&c1};
    fake.inCallback++;
    s.r.on_help(s.r.ctx, id);
    s.r.on_clear(s.r.ctx, id, list, 1);
    clearedEarly = help || !cleared.isEmpty();
    fake.inCallback--;
    expect(!clearedEarly, "Help and Clear reach the host after the callback returned");
    expect(waitFor([&]() {
        return help && cleared.size() == 1;
    }), "Help and Clear reach the host, Clear with the profile's cookies");
    host.finish(3000);
}

static void checkTeardown(const QString &project)
{
    const QString profile = QDir::cleanPath(QDir(project).absolutePath());
    BrowserLoginHost host;
    host.pick(QString(), &fakeGet);
    bool ended = false;
    LoginWindowRequest r;
    r.project = project;
    r.onFinished = [&](const LoginSessionEnd & e) {
        ended = e.result == HTS_BL_RESULT_DISCARDED;
    };
    host.open(r);
    fake.log.clear();
    fake.closes = 0;
    fake.losesCloses = 1;
    host.forget(project);
    expect(fake.closes == 1 && !fake.log.contains("forget " + profile), "forget() closes the window and waits");
    expect(waitFor([&]() {
        return fake.log.contains("forget " + profile);
    }), "forget() drops the profile once the window has ended");
    expect(fake.closes >= 2 && ended, "each teardown tick asks a window that is still open to close again");

    // A teardown tick inside a pumping call must wait for it.
    host.open(r);
    fake.log.clear();
    host.forget(project);
    host.cookies(project + "/other");
    expect(waitFor([&]() {
        return fake.log.contains("forget " + profile);
    }), "forget() runs after the pumping call");

    // A teardown tick inside a dialog's loop must wait for it.
    QDialog dialog;
    dialog.setModal(true);
    dialog.show();
    fake.log.clear();
    host.forget(project);
    waitFor([]() {
        return false;
    }, 300);
    expect(!fake.log.contains("forget " + profile), "forget() waits while a modal dialog is open");
    dialog.hide();
    expect(waitFor([&]() {
        return fake.log.contains("forget " + profile);
    }), "forget() runs once the dialog closed");

    const QList<QNetworkCookie> held = host.cookies(project);
    expect(held.size() == 1 && held.first().domain() == "login.example", "cookies() reads the profile");
    host.finish(3000);
}

static void checkLibrary(const QString &dir)
{
    const QString log = dir + "/fake.log";
    qputenv("FAKE_BL_LOG", QFile::encodeName(log));

    for (const char *mode : {"null", "abi"}) {
        QFile::remove(log);
        qputenv("FAKE_BL_MODE", mode);
        BrowserLoginHost host;
        expect(!host.pick(FAKE_LOGIN_LIBRARY, nullptr) && !host.libraryError().isEmpty(),
               "a library without a usable table is refused");
        expect(readLog(log) == "get\nunload\n", "a refused library is unloaded");
    }

    QFile::remove(log);
    qputenv("FAKE_BL_MODE", "null");
    BrowserLoginHost fallback;
    expect(fallback.pick(FAKE_LOGIN_LIBRARY, &fakeGet) && fallback.hasBackend(),
           "a refused library falls back to the in-process backend");
    fallback.finish(3000);

    BrowserLoginHost missing;
    expect(!missing.pick(dir + "/missing-library", nullptr) && !missing.libraryError().isEmpty(),
           "a missing library gives a reason");

    QFile::remove(log);
    qputenv("FAKE_BL_MODE", "ok");
    {
        BrowserLoginHost host;
        expect(host.pick(FAKE_LOGIN_LIBRARY, &fakeGet), "a library serving our ABI is loaded");
        LoginWindowRequest r;
        r.project = dir + "/p";
        host.open(r);
        expect(host.finish(3000), "finish() ends with the library loaded");
    }
    const QString profile = QDir::cleanPath(QDir(dir + "/p").absolutePath());
    expect(readLog(log) == "get\nopen " + profile + "\nclose\nforget " + profile + "\nunload\n",
           "the library's windows close, then its profiles are forgotten, then it is unloaded");
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir dir;
    QWidget parent;

    checkTable();
    checkCookie();
    checkSession(&parent, dir.path() + "/project/./");
    checkPrivateProfile(dir.path());
    checkClearAndHelp(dir.path() + "/project");
    checkTeardown(dir.path() + "/project");
    checkLibrary(dir.path());

    for (const QString &v : fake.violations) {
        expect(false, qPrintable("the backend saw: " + v));
    }

    return exitCode();
}
