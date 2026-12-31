// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks the host side of the browser login API against fake backends.
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QPointer>
#include <QTemporaryDir>
#include <QTimer>
#include <QWidget>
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
    int32_t cookiesResult = HTS_BL_RESULT_OK;
    hts_browser_login_id endInCookies = 0;
    int forgetBusy = 0;
    int forgetPumpMs = 0;
    bool forgetBusyLate = false;  ///< Should the next forget() answer BUSY after it pumped?
    std::function<bool()> pumpUntil;  ///< Ends the next pumping call once it holds, rather than after a fixed time.
    bool forgetEndsWindows = false;
    bool endInOpen = false;
    std::function<void()> atForgetStart;
    std::function<void()> atForgetEnd;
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
    *result = HTS_BL_RESULT_OK;

    // This backend breaks the rule that open() runs no callback.
    if (fake.endInOpen) {
        r->on_finished(r->ctx, ++fake.lastId, HTS_BL_RESULT_DISCARDED);
        return fake.lastId;
    }

    fake.open.insert(++fake.lastId, s);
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
    s.r.on_info(s.r.ctx, "final-url", "https://login.example:8443/home?a=%zz");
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

void pump(int ms)
{
    const std::function<bool()> until = fake.pumpUntil;
    fake.pumpUntil = nullptr;

    if (until) {
        waitFor(until, 10000);
        return;
    }

    QElapsedTimer clock;
    clock.start();

    do {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    } while (clock.elapsed() < ms);
}

void HTS_BL_CALL fakeClose(hts_browser_login_id id, int32_t mode)
{
    (void) mode;
    fake.closes++;

    if (fake.losesCloses > 0) {
        fake.losesCloses--;
        return;
    }

    QTimer::singleShot(0, qApp, [id]() {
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

    (void) profile;
    fake.pumpingNow = true;

    // Callbacks of other sessions may run inside a pumping call.
    if (fake.endInCookies != 0) {
        endSession(fake.endInCookies, HTS_BL_RESULT_DISCARDED);
        fake.endInCookies = 0;
    }

    pump(300);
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
    return fake.cookiesResult;
}

/// Runs HOOK once, if set.
void runOnce(std::function<void()> &hook)
{
    if (hook) {
        const std::function<void()> f = hook;
        hook = nullptr;
        f();
    }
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

    if (fake.forgetBusy > 0) {
        fake.forgetBusy--;
        fake.log << QString("busy %1").arg(profile);
        return HTS_BL_RESULT_BUSY;
    }

    runOnce(fake.atForgetStart);

    // The spec lets forget() end the profile's windows itself.
    for (hts_browser_login_id id : fake.open.keys()) {
        if (fake.forgetEndsWindows && fake.open.value(id).profile == profile) {
            endSession(id, HTS_BL_RESULT_DISCARDED);
        }
    }

    if (fake.forgetPumpMs > 0) {
        fake.pumpingNow = true;
        pump(fake.forgetPumpMs);
        fake.pumpingNow = false;
    }

    for (const FakeSession &s : fake.open) {
        if (s.profile == profile) {
            violation("forget() with a window of the profile still open");
        }
    }

    runOnce(fake.atForgetEnd);

    if (fake.forgetBusyLate) {
        fake.forgetBusyLate = false;
        fake.log << QString("busy %1").arg(profile);
        return HTS_BL_RESULT_BUSY;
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

/// Serves a second backend, distinct from fakeGet's.
const hts_browser_login_api *HTS_BL_CALL otherGet(uint32_t abi)
{
    static hts_browser_login_api other;
    other = fakeTable;
    return abi == HTS_BROWSER_LOGIN_ABI ? &other : nullptr;
}

const hts_browser_login_api *HTS_BL_CALL noTable(uint32_t)
{
    return nullptr;
}

/// Collects the warnings logged while it lives.
struct Warnings {
    static QStringList seen;
    QtMessageHandler previous;

    Warnings()
    {
        seen.clear();
        previous = qInstallMessageHandler([](QtMsgType, const QMessageLogContext &, const QString &m) {
            seen << m;
        });
    }
    ~Warnings()
    {
        qInstallMessageHandler(previous);
    }
};

QStringList Warnings::seen;

QString readLog(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

/// Checks the library's log at PATH, and prints it when it differs.
void expectLog(const QString &path, const QString &want, const char *what)
{
    const QString got = readLog(path);
    expect(got == want, what);

    if (got != want) {
        std::printf("  log: %s\n", qPrintable(QString(got).replace('\n', '|')));
    }
}

/// Deletes *HOST from inside the library's pumping call, then lets that call return.
void deleteThenStopPump(BrowserLoginHost **host)
{
    qputenv("FAKE_BL_PUMP", "run");
    QTimer::singleShot(0, *host, [host]() {
        delete *host;
        *host = nullptr;
        qputenv("FAKE_BL_PUMP", "stop");
    });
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
    const LoginOpen opened = none.open(LoginWindowRequest());
    expect(opened.id == 0 && opened.result == HTS_BL_RESULT_NO_RUNTIME,
           "open() without a backend answers NO_RUNTIME");
    expect(!none.available(), "no backend is not available");

    BrowserLoginHost twice;
    QString why;
    expect(twice.pick(QString(), &fakeGet) && !twice.pick(QString(), &otherGet, &why) && !why.isEmpty()
           && twice.hasBackend(), "a second pick() is refused and says why");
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

    c.host_only = 1;
    c.domain = "..login.example";
    c.same_site = HTS_BL_SAMESITE_STRICT;
    q = loginCookieFrom(&c);
    expect(q.domain() == "login.example", "a host-only cookie loses every leading dot");
    expect(q.sameSitePolicy() == QNetworkCookie::SameSite::Strict, "a Strict cookie stays Strict");

    c.size = HTS_BL_COOKIE_SIZE_1 - 1;
    expect(loginCookieFrom(&c).name().isEmpty(), "a cookie below the ABI 1 size is skipped");
}

enum CookieFlags { DomainCookie = 0, HostOnly = 1, HttpOnly = 2 };

static hts_browser_login_cookie cookie(const char *name, const char *domain, int flags,
                                       uint32_t size = sizeof(hts_browser_login_cookie))
{
    hts_browser_login_cookie c = {};
    c.size = size;
    c.name = name;
    c.value = "v";
    c.domain = domain;
    c.path = "/";
    c.expires = -1;
    c.host_only = (flags & HostOnly) != 0;
    c.http_only = (flags & HttpOnly) != 0;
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

    const LoginOpen opened = host.open(r);
    const hts_browser_login_id id = opened.id;
    expect(id != 0 && opened.result == HTS_BL_RESULT_OK, "open() gives an id");
    expect(fake.open.value(id).profile == QDir::cleanPath(QDir(project).absolutePath()).toUtf8(),
           "the project's windows share a profile named after its folder");
    expect(fake.open.value(id).r.profile_mode == HTS_BL_PROFILE_MEMORY, "the profile stays in memory");
    expect(fake.parent == reinterpret_cast<void *>(parent->window()->winId()), "the backend gets the native parent window");
    expect(fake.texts == QStringList({"Title", "(null)", "Done"}), "the texts go in order, an empty one as NULL");
    expect(!fake.helpShown, "no Help callback hides the Help button");

    bool earlyDelivery = true;
    endSession(id, HTS_BL_RESULT_DONE_BUTTON,
    {cookie("sid", "login.example", HostOnly | HttpOnly), cookie("pref", "example.org", DomainCookie), cookie("short", "x.example", HostOnly, 8)},
    [&]() {
        earlyDelivery = finishedRan;
    });
    expect(!earlyDelivery, "the host's end runs after on_finished returned, never inside it");
    fake.closes = 0;
    host.close(id, HTS_BL_CLOSE_DISCARD);
    host.close(id + 1000, HTS_BL_CLOSE_DISCARD);
    expect(fake.closes == 0, "close() of an ended or unknown window does not reach the backend");
    expect(waitFor([&]() {
        return finishedRan;
    }), "the end is delivered from the event loop");
    expect(end.done() && end.cookies.size() == 2, "Done keeps the cookies, without one below the ABI 1 size");
    expect(end.userAgent == "FakeAgent/1" && end.finalUrl == "https://login.example:8443/home?a=%zz",
           "the window's User-Agent and last page are kept");
    expect(end.sites == QList<QUrl>({QUrl("https://login.example:8443")}), "only web sites are kept");
    const LoginBundle b = end.bundle("https://login.example/");
    expect(b.agent == "FakeAgent/1" && b.hosts == "login.example,example.org",
           "the login lists the sites, then the cookie domains");
    expect(b.cookies.size() == 2 && b.cookies[0].domain == "login.example" && b.cookies[0].hostOnly
           && b.cookies[0].httpOnly && b.cookies[1].domain == "example.org" && !b.cookies[1].hostOnly,
           "the login keeps HttpOnly and domain cookies");

    expect(host.finish(3000) && fake.log.contains("forget " + QDir::cleanPath(QDir(project).absolutePath())),
           "finish() forgets every profile used");
    expect(!host.hasBackend(), "finish() drops the backend");
}

static void checkPrivateProfile(const QString &dir)
{
    QByteArray pa;
    QByteArray pb;
    {
        BrowserLoginHost host;
        host.pick(QString(), &fakeGet);
        fake.log.clear();
        const hts_browser_login_id a = host.open(LoginWindowRequest()).id;
        LoginWindowRequest r;
        r.project = dir + "/../escape";
        const hts_browser_login_id b = host.open(r).id;
        pa = fake.open.value(a).profile;
        pb = fake.open.value(b).profile;
        expect(pa.startsWith("httraqt-window-") && pb.startsWith("httraqt-window-") && pa != pb,
               "a window without a usable project gets a profile of its own, never the backend's shared one");
        endSession(a, HTS_BL_RESULT_DONE_BUTTON);
        expect(waitFor([&]() {
            return fake.log.contains("forget " + QString::fromUtf8(pa));
        }), "a window's own profile is dropped when it ends");
        host.finish(3000);
        expect(fake.log.contains("forget " + QString::fromUtf8(pb)), "finish() drops the other window's own profile");
    }

    BrowserLoginHost second;
    second.pick(QString(), &fakeGet);
    const QByteArray pc = fake.open.value(second.open(LoginWindowRequest()).id).profile;
    expect(pc.startsWith("httraqt-window-") && pc != pa && pc != pb,
           "a later host never reuses a destroyed host's private profile name");
    second.finish(3000);
}

static void checkDeletedWorkingDir(const QString &dir)
{
    BrowserLoginHost host;
    host.pick(QString(), &fakeGet);
    const QByteArray own = fake.open.value(host.open(LoginWindowRequest()).id).profile;
    const QString cwd = QDir::currentPath();
    QDir(dir).mkdir("gone");
    QDir::setCurrent(dir + "/gone");

    // Windows cannot remove the working directory.
    if (QDir(dir).rmdir("gone")) {
        LoginWindowRequest r;
        r.project = QString::fromUtf8(own);
        const QByteArray got = fake.open.value(host.open(r).id).profile;
        expect(got.startsWith("httraqt-window-") && got != own,
               "a relative project without a working directory never shares a private window's profile");
        expect(host.cookies(r.project).isEmpty(), "cookies() of a relative project without a working directory reads nothing");
    }

    QDir::setCurrent(cwd);
    host.finish(3000);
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
    const hts_browser_login_id id = host.open(r).id;
    expect(fake.helpShown, "a Help callback shows the Help button");
    const FakeSession s = fake.open.value(id);
    const hts_browser_login_cookie c1 = cookie("sid", "login.example", HostOnly | HttpOnly);
    const hts_browser_login_cookie *list[] = {&c1};
    s.r.on_help(s.r.ctx, id);
    s.r.on_clear(s.r.ctx, id, list, 1);
    clearedEarly = help || !cleared.isEmpty();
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

    // So must the teardown of a window that ended inside the pumping call.
    fake.log.clear();
    fake.endInCookies = host.open(LoginWindowRequest()).id;
    const QString own = QString::fromUtf8(fake.open.value(fake.endInCookies).profile);
    host.cookies(project + "/other");
    expect(waitFor([&]() {
        return fake.log.contains("forget " + own);
    }), "a window that ends inside a pumping call drops its profile after it");

    fake.log.clear();
    fake.forgetBusy = 1;
    host.forget(project);
    expect(waitFor([&]() {
        return fake.log == QStringList({"busy " + profile, "forget " + profile});
    }), "a forget() answering BUSY is tried again at the next tick");

    const QList<QNetworkCookie> held = host.cookies(project);
    expect(held.size() == 1 && held.first().domain() == "login.example", "cookies() reads the profile");
    fake.cookiesResult = HTS_BL_RESULT_NO_BROWSER;
    expect(host.cookies(project).isEmpty(), "cookies() gives nothing when the backend reports a failure");
    fake.cookiesResult = HTS_BL_RESULT_OK;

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

    fake.log.clear();
    expect(host.finish(3000) && !fake.log.contains("forget " + profile), "finish() skips a profile already forgotten");
    expect(fake.log.contains("forget " + profile + "/other"), "finish() forgets a profile that only cookies() read");
}

static void checkBusyThenDestroy(const QString &project)
{
    const QString profile = QDir::cleanPath(QDir(project).absolutePath());
    BrowserLoginHost *host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    fake.log.clear();
    fake.forgetBusy = 1;
    host->forget(project);
    waitFor([&]() {
        return fake.log.contains("busy " + profile);
    });
    delete host;
    expect(fake.log == QStringList({"busy " + profile, "forget " + profile}),
           "the destructor forgets a profile whose forget() answered BUSY");
}

static void checkReopenDuringForget(const QString &project)
{
    const QString profile = QDir::cleanPath(QDir(project).absolutePath());
    BrowserLoginHost host;
    host.pick(QString(), &fakeGet);
    LoginWindowRequest r;
    r.project = project;
    host.open(r);
    fake.atForgetEnd = [&]() {
        host.open(r);
    };
    fake.log.clear();
    host.forget(project);
    waitFor([&]() {
        return fake.log.contains("forget " + profile);
    });
    fake.log.clear();
    expect(host.finish(3000) && fake.log.contains("forget " + profile),
           "a window opened during forget() gets its profile forgotten again");
}

/// Destroys the host from code its own events run, as an owner closing the main window does.
static void checkHostDeleted(QWidget *parent, const QString &project)
{
    BrowserLoginHost *host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    LoginWindowRequest r;
    r.parent = parent;
    r.project = project;
    r.onFinished = [&](const LoginSessionEnd &) {
        delete host;
        host = nullptr;
    };
    endSession(host->open(r).id, HTS_BL_RESULT_DONE_BUTTON);
    expect(waitFor([&]() {
        return host == nullptr;
    }), "a window's end may delete the host");

    const QString profile = QDir::cleanPath(QDir(project).absolutePath());
    host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    host->close(host->open(r).id, HTS_BL_CLOSE_DISCARD);
    fake.log.clear();
    fake.pumpUntil = [&]() {
        return host == nullptr;
    };
    expect(host->cookies(project).isEmpty() && host == nullptr,
           "a host deleted inside its own cookies() call gives nothing and touches nothing");
    expect(fake.log == QStringList({"forget " + profile}), "a host deleted inside cookies() forgets its profile after it");

    const QString other = project + "/other";
    host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    host->cookies(project);
    host->cookies(other);
    host->forget(project);
    host->forget(other);
    fake.log.clear();
    fake.forgetPumpMs = 100;
    fake.pumpUntil = [&]() {
        return host == nullptr;
    };
    fake.atForgetStart = [&]() {
        QTimer::singleShot(0, host, [&]() {
            delete host;
            host = nullptr;
        });
    };
    expect(waitFor([&]() {
        return host == nullptr;
    }) && fake.log.contains("forget " + profile) && fake.log.contains("forget " + profile + "/other"),
    "a host deleted inside its own forget() call still forgets its other profile");

    host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    host->forget(project);
    fake.log.clear();
    fake.forgetBusyLate = true;
    fake.pumpUntil = [&]() {
        return host == nullptr;
    };
    fake.atForgetStart = [&]() {
        QTimer::singleShot(0, host, [&]() {
            delete host;
            host = nullptr;
        });
    };
    expect(waitFor([&]() {
        return host == nullptr;
    }) && fake.log == QStringList({"busy " + profile, "forget " + profile}),
    "a profile whose forget() deleted the host, then answered BUSY, is forgotten again");
    fake.forgetPumpMs = 0;
    fake.pumpUntil = nullptr;
    fake.atForgetStart = nullptr;
}

/// Destroys a host with its teardown tick armed, so release() pumps inside forget() while the tick is due.
static void checkDestroyWithTickArmed(const QString &project)
{
    BrowserLoginHost *host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    host->cookies(project);
    host->forget(project + "/other2");
    const qsizetype seen = fake.violations.size();
    fake.log.clear();
    fake.forgetPumpMs = 200;
    delete host;
    fake.forgetPumpMs = 0;
    expect(fake.violations.size() == seen && fake.log.size() == 2
           && fake.log.contains("forget " + QDir::cleanPath(QDir(project).absolutePath()))
           && fake.log.contains("forget " + QDir::cleanPath(QDir(project + "/other2").absolutePath())),
           "a destroyed host runs no teardown tick inside its own release()");
}

/// Reads a new profile from a window's end while finish() runs.
static void checkCookiesDuringFinish(const QString &project)
{
    const QString other = QDir::cleanPath(QDir(project + "/other").absolutePath());
    BrowserLoginHost host;
    host.pick(QString(), &fakeGet);
    LoginWindowRequest r;
    r.project = project;
    r.onFinished = [&](const LoginSessionEnd &) {
        host.cookies(project + "/other");
    };
    host.open(r);
    fake.log.clear();
    const bool finished = host.finish(3000);
    expect(finished && fake.log.contains("forget " + other), "finish() forgets a profile that cookies() reads meanwhile");
}

/// Checks that a backend serves one live host only.
static void checkSecondHost()
{
    QString why;
    BrowserLoginHost *first = new BrowserLoginHost;
    first->pick(QString(), &fakeGet);
    BrowserLoginHost second;
    expect(!second.pick(QString(), &fakeGet, &why) && !second.hasBackend() && why.contains("another host"),
           "a second host cannot pick a backend that a live host holds");
    delete first;
    expect(second.pick(QString(), &fakeGet), "a backend is free again once its host is gone");
}

/// Picks the backend again while a deleted host still pumps in it.
static void checkDyingHostHoldsBackend(const QString &project)
{
    const QString profile = QDir::cleanPath(QDir(project).absolutePath());
    BrowserLoginHost *host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    bool taken = true;
    QObject scope; // cancels the timer before taken goes away
    fake.pumpUntil = [&]() {
        return host == nullptr;
    };
    QTimer::singleShot(0, host, [&]() {
        delete host;
        host = nullptr;
        BrowserLoginHost next;
        taken = next.pick(QString(), &fakeGet);
    });
    fake.log.clear();
    host->cookies(project);
    fake.pumpUntil = nullptr;
    expect(!taken && fake.log == QStringList({"forget " + profile}),
           "a host deleted inside cookies() holds the backend until its profiles are forgotten");

    host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    host->cookies(project);
    taken = true;
    fake.forgetPumpMs = 100;
    fake.atForgetStart = [&]() {
        QTimer::singleShot(0, &scope, [&]() {
            BrowserLoginHost next;
            taken = next.pick(QString(), &fakeGet);
        });
    };
    delete host;
    fake.forgetPumpMs = 0;
    fake.atForgetStart = nullptr;
    expect(!taken, "a destroyed host holds the backend while its release forgets");
}

/// Destroys the host inside its own finish(), from a window's end or from a deleteLater() queued before.
static void checkFinishDeletes(const QString &project)
{
    BrowserLoginHost *host = new BrowserLoginHost;
    BrowserLoginHost *finishing = host;
    host->pick(QString(), &fakeGet);
    LoginWindowRequest r;
    r.project = project;
    r.onFinished = [&](const LoginSessionEnd &) {
        delete host;
        host = nullptr;
    };
    host->open(r);
    expect(!finishing->finish(3000) && host == nullptr, "finish() of a host that a window's end deletes returns false");

    host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    r.onFinished = nullptr;
    host->open(r);
    const QPointer<BrowserLoginHost> watch(host);
    host->deleteLater();
    fake.forgetEndsWindows = true;
    expect(!host->finish(3000) && watch.isNull(), "finish() of a host that an earlier deleteLater() deletes returns false");
    fake.forgetEndsWindows = false;
}

/// Destroys the host while a window it opened still runs, as after a finish() that timed out.
static void checkOrphan(const QString &project)
{
    const QString profile = QDir(project).absolutePath();
    BrowserLoginHost *host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    bool reached = false;
    LoginWindowRequest r;
    r.project = project;
    r.onHelp = [&]() {
        reached = true;
    };
    r.onClear = [&](const QList<QNetworkCookie> &) {
        reached = true;
    };
    r.onFinished = [&](const LoginSessionEnd &) {
        reached = true;
    };
    const hts_browser_login_id id = host->open(r).id;
    fake.log.clear();
    fake.forgetBusy = 1;
    {
        const Warnings warnings;
        delete host;
        expect(warnings.seen.size() == 1 && warnings.seen.first().contains("finish()"),
               "a host destroyed with a window open warns that finish() was skipped");
    }
    expect(fake.log.contains("busy " + profile), "the destructor tries to forget the profile of a window still open");

    const FakeSession s = fake.open.value(id);
    s.r.on_help(s.r.ctx, id);
    s.r.on_clear(s.r.ctx, id, nullptr, 0);
    endSession(id, HTS_BL_RESULT_BROWSER_GONE);
    expect(!reached, "a window that outlives its host reaches nothing of it");
}

/// Destroys the host while its destructor's forget() pumps, with one end queued and one window still open.
static void checkDestroyDeliversNothing(const QString &project)
{
    BrowserLoginHost *host = new BrowserLoginHost;
    host->pick(QString(), &fakeGet);
    int reached = 0;
    LoginWindowRequest r;
    r.project = project;
    r.onHelp = [&]() {
        reached++;
    };
    r.onClear = [&](const QList<QNetworkCookie> &) {
        reached++;
    };
    r.onFinished = [&](const LoginSessionEnd &) {
        reached++;
    };
    endSession(host->open(r).id, HTS_BL_RESULT_DONE_BUTTON);
    const hts_browser_login_id id = host->open(r).id;
    fake.atForgetStart = [id]() {
        const FakeSession s = fake.open.value(id);
        s.r.on_help(s.r.ctx, id);
        s.r.on_clear(s.r.ctx, id, nullptr, 0);
    };
    fake.forgetEndsWindows = true;
    fake.forgetPumpMs = 100;
    delete host;
    fake.forgetEndsWindows = false;
    fake.forgetPumpMs = 0;
    expect(reached == 0, "a host being destroyed runs no owner callback, even while its destructor pumps");
}

/// Checks that the host survives a backend calling on_finished inside open(), which the spec forbids.
static void checkEndInOpen()
{
    BrowserLoginHost host;
    host.pick(QString(), &fakeGet);
    bool reached = false;
    LoginWindowRequest r;
    r.onFinished = [&](const LoginSessionEnd &) {
        reached = true;
    };
    fake.endInOpen = true;
    const LoginOpen opened = host.open(r);
    fake.endInOpen = false;
    const bool finished = host.finish(3000);
    expect(!reached && finished, "an end inside open() is dropped, and finish() does not wait for it");
    expect(opened.id == 0, "an end inside open() reports the window as not opened");
}

/// finish() after quit() cannot run the event loop, so it must say so.
static void checkFinishAfterQuit(QApplication &app)
{
    BrowserLoginHost host;
    host.pick(QString(), &fakeGet);
    bool early = true;
    const Warnings warnings;
    QTimer::singleShot(0, &host, [&]() {
        QCoreApplication::quit();
        early = host.finish(1000);
    });
    app.exec();
    expect(!early && warnings.seen.size() == 1 && warnings.seen.first().contains("quit()"),
           "finish() after quit() fails and says why");
    expect(host.finish(3000), "finish() after exec() returned works");
}

static void checkLibrary(const QString &dir)
{
    const QString log = dir + "/fake.log";
    qputenv("FAKE_BL_LOG", QFile::encodeName(log));
    // A library that pick() refuses stays loaded, so the refusal cases run on a copy and later cases see the original unload.
    const QFileInfo library(FAKE_LOGIN_LIBRARY);
    const auto copyOf = [&](const QString &prefix) {
        const QString copy = dir + "/" + prefix + library.fileName();
        expect(QFile::copy(library.filePath(), copy), "the fake library is copied");
        return copy;
    };
    const QString refused = copyOf("refused-");
    QString why;

    for (const char *mode : {"null", "abi"}) {
        QFile::remove(log);
        qputenv("FAKE_BL_MODE", mode);
        BrowserLoginHost host;
        expect(!host.pick(refused, nullptr, &why) && !why.isEmpty(), "a library without a usable table is refused");
        expect(readLog(log) == "get\n", "a refused library stays loaded");
    }

    QFile::remove(log);
    BrowserLoginHost noEntry;
    expect(!noEntry.pick(FAKE_NO_ENTRY_LIBRARY, nullptr, &why) && why.contains("entry") && readLog(log).isEmpty(),
           "a library without the entry point is refused and stays loaded");

    QFile::remove(log);
    qputenv("FAKE_BL_MODE", "null");
    BrowserLoginHost fallback;
    expect(fallback.pick(refused, &fakeGet, &why) && fallback.hasBackend() && !why.isEmpty(),
           "a refused library falls back to the in-process backend, and says why");
    fallback.finish(3000);

    QFile::remove(log);
    qputenv("FAKE_BL_MODE", "noruntime");
    const QString noRuntime = copyOf("noruntime-");
    {
        BrowserLoginHost host;
        expect(host.pick(noRuntime, &fakeGet, &why) && why.contains("runtime") && host.available(),
               "a library without its runtime gives way to the in-process table");
        LoginWindowRequest r;
        r.project = dir + "/p";
        host.open(r);
        host.finish(3000);
    }
    expect(readLog(log) == "get\n", "a library without its runtime is dropped and opens no window");
    {
        BrowserLoginHost host;
        expect(host.pick(refused, nullptr, &why) && why.isEmpty() && !host.available(),
               "with no in-process table, a library without its runtime is kept");
    }

    BrowserLoginHost missing;
    expect(!missing.pick(dir + "/missing-library", nullptr, &why) && !why.isEmpty(), "a missing library gives a reason");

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
    expect(readLog(log) == "get\nopen " + profile + "\nclose\nend\nforget " + profile + "\nunload\n",
           "the library's windows close, then its profiles are forgotten, then it is unloaded");

    QFile::remove(log);
    {
        BrowserLoginHost host;
        host.pick(FAKE_LOGIN_LIBRARY, nullptr);
        bool ended = false;
        LoginWindowRequest r;
        r.project = dir + "/p";
        r.onFinished = [&](const LoginSessionEnd &) {
            ended = true;
        };
        host.close(host.open(r).id, HTS_BL_CLOSE_DISCARD);
        waitFor([&]() {
            return ended;
        });
    }
    expect(readLog(log) == "get\nopen " + profile + "\nclose\nend\nforget " + profile + "\nunload\n",
           "a host destroyed without finish() forgets its profiles before it unloads the library");

    QFile::remove(log);
    qputenv("FAKE_BL_MODE", "pump");
    {
        BrowserLoginHost *host = new BrowserLoginHost;
        host->pick(FAKE_LOGIN_LIBRARY, nullptr);
        deleteThenStopPump(&host);
        host->cookies(dir + "/p");
        expectLog(log, "get\ncookies " + profile + "\ncookies end\nforget " + profile + "\nunload\n",
                  "a library host deleted inside cookies() forgets the profile once the call returned, then unloads");
    }

    QFile::remove(log);
    qputenv("FAKE_BL_MODE", "ok");
    {
        BrowserLoginHost host;
        host.pick(FAKE_LOGIN_LIBRARY, nullptr);
        BrowserLoginHost second;
        QString held;
        expect(!second.pick(FAKE_LOGIN_LIBRARY, &fakeGet, &held) && !second.hasBackend() && held.contains("another host"),
               "a second host cannot pick a library that a live host holds, nor fall back to the in-process backend");
        LoginWindowRequest r;
        r.project = dir + "/p";
        host.open(r);
        // Under Qt 6.4, a refusal that unloads crashes here.
        expect(host.finish(3000) && readLog(log).startsWith("get\nget\nopen " + profile + "\nclose\nend\nforget " + profile + "\n"),
               "the host that holds the library still runs it after a second host was refused");
    }

    QFile::remove(log);
    {
        BrowserLoginHost host;
        host.pick(FAKE_LOGIN_LIBRARY, nullptr);
        LoginWindowRequest r;
        r.project = dir + "/p";
        host.open(r);

        for (const char *mode : {"null", "abi"}) {
            qputenv("FAKE_BL_MODE", mode);
            BrowserLoginHost later;
            expect(!later.pick(FAKE_LOGIN_LIBRARY, nullptr), "a later host is refused a library that now serves no usable table");
        }

        qputenv("FAKE_BL_MODE", "ok");
        // Under Qt 6.4, a refusal that unloads crashes here.
        expect(host.finish(3000)
               && readLog(log).startsWith("get\nopen " + profile + "\nget\nget\nclose\nend\nforget " + profile + "\n"),
               "the host still runs its library after a later host refused that library's table");
    }

    // These cases run last, because they leave their library loaded and held for good.
    // The BUSY case runs a copy, because its orphan holds that library for good and the next case needs the original.
    const QString copy = copyOf("copy-");
    QFile::remove(log);
    qputenv("FAKE_BL_MODE", "busy");
    {
        const Warnings warnings;
        BrowserLoginHost *host = new BrowserLoginHost;
        host->pick(copy, nullptr);
        deleteThenStopPump(&host);
        host->cookies(dir + "/p");
        expect(readLog(log) == "get\ncookies " + profile + "\ncookies end\nbusy " + profile + "\n" && warnings.seen.size() == 1
               && warnings.seen.first().contains("call finish() first"),
               "a library host deleted inside cookies() stays loaded when forget() is BUSY");
        BrowserLoginHost later;
        QString held;
        expect(!later.pick(copy, nullptr, &held) && held.contains("another host"),
               "a later host cannot pick a library that a BUSY forget() left held");
    }

    QFile::remove(log);
    {
        const Warnings warnings;
        {
            BrowserLoginHost host;
            host.pick(FAKE_LOGIN_LIBRARY, nullptr);
            LoginWindowRequest r;
            r.project = dir + "/p";
            host.open(r);
        }
        expect(warnings.seen.size() == 1 && warnings.seen.first().contains("call finish() first"),
               "a library host destroyed with a window open warns");
    }
    {
        BrowserLoginHost later;
        QString held;
        // Under Qt 6.4, a later host that unloads the library crashes at the window's end below.
        expect(!later.pick(FAKE_LOGIN_LIBRARY, nullptr, &held) && held.contains("another host"),
               "a later host cannot pick a library whose window outlived its host");
    }
    waitFor([&]() {
        return readLog(log).endsWith("\nend\n");
    });
    expect(readLog(log) == "get\nopen " + profile + "\nclose\nbusy " + profile + "\nget\nend\n",
           "a library whose window outlives the host stays loaded, and that window ends safely");
}

/// BUNDLED means this test runs from inside an app that ships its backend.
static void checkSystemLibrary(bool bundled)
{
    const QString lib = systemLoginLibrary();
    const QString appDir = QCoreApplication::applicationDirPath();
#if defined(Q_OS_WIN)
    expect(lib == QDir::toNativeSeparators(appDir + "/WhttBrowserLogin.dll"), "Windows loads the DLL beside the program");
#elif defined(Q_OS_MACOS)
    if (appDir.endsWith(".app/Contents/MacOS")) {
        expect(lib == QDir::cleanPath(appDir + "/../PlugIns/libhtsbrowserlogin-wk.dylib"),
               "macOS loads the WKWebView backend from the app's PlugIns folder");
    } else {
        expect(lib.isEmpty(), "outside an app bundle, macOS loads no login library");
    }
#else
    expect(lib.isEmpty(), "Linux has no system login library");
#endif

    BrowserLoginHost host;
    QString version;
    expect(host.pick(lib, &fakeGet) && host.available(&version), "the app picks a login backend");

    if (bundled) {
        expect(version != "fake 1.0", "the bundled library wins over the in-process table");
    } else if (!QFile::exists(lib)) {
        expect(version == "fake 1.0", "without the library, the in-process table is picked");
    }
}

int main(int argc, char **argv)
{
    // A FAIL line printed before a crash must still reach the log. MSVC refuses _IOLBF with no buffer.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QApplication app(argc, argv);

    if (app.arguments().contains("--bundled")) {
        checkSystemLibrary(true);
        return exitCode();
    }

    QTemporaryDir dir;
    QWidget parent;
    QWidget child(&parent);

    checkTable();
    checkCookie();
    checkSession(&child, dir.path() + "/project/./");
    checkPrivateProfile(dir.path());
    checkDeletedWorkingDir(dir.path());
    checkClearAndHelp(dir.path() + "/project");
    checkTeardown(dir.path() + "/project");
    checkReopenDuringForget(dir.path() + "/project");
    checkBusyThenDestroy(dir.path() + "/project");
    checkHostDeleted(&parent, dir.path() + "/project");
    checkFinishDeletes(dir.path() + "/project");
    checkCookiesDuringFinish(dir.path() + "/project");
    checkSecondHost();
    checkDyingHostHoldsBackend(dir.path() + "/project");
    checkDestroyWithTickArmed(dir.path() + "/project");
    checkOrphan(dir.path() + "/project");
    checkDestroyDeliversNothing(dir.path() + "/project");
    checkEndInOpen();
    checkFinishAfterQuit(app);
    checkLibrary(dir.path());
    checkSystemLibrary(false);

    for (const QString &v : fake.violations) {
        expect(false, qPrintable("the backend saw: " + v));
    }

    return exitCode();
}
