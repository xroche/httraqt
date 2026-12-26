// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Drives the Qt WebEngine login backend through the browser-login C API, against a local server.

#include <QApplication>
#include <QDeadlineTimer>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>
#include <cstring>
#include <functional>
#include <thread>
#include "check.h"
#include "qtbrowserlogin.h"

static const hts_browser_login_api *api = nullptr;
static const hts_browser_login_test_api *tapi = nullptr;
static QString base;
static bool profileWarned = false;

static void watchWarnings(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    if (msg.contains("Release of profile requested")) {
        profileWarned = true;
    }

    std::fprintf(stderr, "%s\n", qPrintable(msg));

    if (type == QtFatalMsg) {
        abort();
    }
}

static void answer(QTcpSocket *s)
{
    const QByteArray path = s->readAll().split(' ').value(1).split('?').value(0);
    QByteArray head = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n";
    QByteArray body = "<html><body>ok</body></html>";

    if (path == "/login") {
        head = "HTTP/1.1 302 Found\r\nLocation: /home\r\nSet-Cookie: sid=secret; Path=/; HttpOnly\r\n";
        body.clear();
    } else if (path == "/missing") {
        head = "HTTP/1.1 404 Not Found\r\nContent-Type: text/html\r\n";
    }

    s->write(head + "Content-Length: " + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
    s->disconnectFromHost();
}

template <typename F> static bool waitFor(F done, int ms = 60000)
{
    QDeadlineTimer deadline(ms);

    while (!deadline.hasExpired() && !done()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    }

    return done();
}

/// What one session reported, in order.
struct Host {
    QStringList events;
    QList<QByteArray> cookies;
    bool httpOnly = false;
    bool hostOnly = false;
    int finished = 0;
    int32_t result = HTS_BL_RESULT_NONE;
    hts_browser_login_id id = 0;
    QWidget *parent = nullptr;
    bool windowGoneAtEnd = true;
    int clears = 0;
    QList<QByteArray> cleared;
    std::function<void(Host *)> whenOpen;
    std::function<void(Host *)> whenFinished;
};

static QDialog *windowOf(QWidget *parent)
{
    const QList<QDialog *> all = parent->findChildren<QDialog *>("BrowserLoginWindow");
    return all.isEmpty() ? nullptr : all.last();
}

static QPushButton *button(QWidget *w, const QString &text)
{
    for (QPushButton *b : w->findChildren<QPushButton *>()) {
        if (b->text() == text) {
            return b;
        }
    }

    return nullptr;
}

static void HTS_BL_CALL onOpen(void *ctx, hts_browser_login_id id)
{
    Host *h = static_cast<Host *>(ctx);
    h->events << "open";
    h->id = id;

    if (h->whenOpen) {
        h->whenOpen(h);
    }
}

static int32_t HTS_BL_CALL onPage(void *ctx, const char *site)
{
    Host *h = static_cast<Host *>(ctx);
    h->events << QString("page:") + site;

    if (h->parent != nullptr && windowOf(h->parent) != nullptr) {
        h->windowGoneAtEnd = false;
    }

    return 1;
}

static void HTS_BL_CALL onInfo(void *ctx, const char *key, const char *)
{
    static_cast<Host *>(ctx)->events << QString("info:") + key;
}

static int32_t HTS_BL_CALL onCookie(void *ctx, const hts_browser_login_cookie *c)
{
    Host *h = static_cast<Host *>(ctx);
    h->events << "cookie";
    h->cookies << c->name;

    if (std::strcmp(c->name, "sid") == 0) {
        h->httpOnly = c->http_only == 1;
        h->hostOnly = c->host_only == 1 && c->size == sizeof(hts_browser_login_cookie);
    }

    return 1;
}

static void HTS_BL_CALL onClear(void *ctx, hts_browser_login_id, const hts_browser_login_cookie *const *cookies,
                                size_t count)
{
    Host *h = static_cast<Host *>(ctx);
    h->clears++;

    for (size_t i = 0; i < count; i++) {
        h->cleared << cookies[i]->name;
    }
}

static void HTS_BL_CALL onFinished(void *ctx, hts_browser_login_id, int32_t result)
{
    Host *h = static_cast<Host *>(ctx);
    h->events << "finished";
    h->finished++;
    h->result = result;

    if (h->whenFinished) {
        h->whenFinished(h);
    }
}

static hts_browser_login_request request(Host *h, const char *profile, const char *path,
        int32_t mode = HTS_BL_PROFILE_MEMORY)
{
    static QByteArray url;
    url = (base + path).toUtf8();
    hts_browser_login_request r;
    std::memset(&r, 0, sizeof(r));
    r.size = sizeof(r);
    r.profile_mode = mode;
    r.parent = h->parent;
    r.url = url.constData();
    r.profile = profile;
    r.ctx = h;
    r.on_open = onOpen;
    r.on_clear = onClear;
    r.on_page = onPage;
    r.on_info = onInfo;
    r.on_cookie = onCookie;
    r.on_finished = onFinished;
    return r;
}

static QList<QByteArray> profileCookies(const char *profile, int32_t mode = HTS_BL_PROFILE_MEMORY)
{
    QList<QByteArray> names;
    const int32_t r = api->cookies(profile, mode, [](void *ctx, const hts_browser_login_cookie * c) -> int32_t {
        static_cast<QList<QByteArray> *>(ctx)->append(c->name);
        return 1;
    }, &names);
    expect(r == HTS_BL_RESULT_OK, "cookies() answers OK outside callbacks");
    return names;
}

struct Trace {
    QStringList events;
    int busyOpens = 0;
    bool openFromTrace = false;
};

static Trace traced;

static void HTS_BL_CALL onTrace(void *, hts_browser_login_id, int32_t event, const char *, int32_t status,
                                const char *detail)
{
    traced.events << QString("%1:%2:%3").arg(event).arg(status).arg(detail == nullptr ? "" : detail);

    if (traced.openFromTrace && event == HTS_BL_EV_OPEN) {
        Host other;
        hts_browser_login_request r = request(&other, "trace", "/home");
        int32_t res = 0;
        traced.busyOpens += api->open(&r, &res) == 0 && res == HTS_BL_RESULT_BUSY ? 1 : 0;
    }
}

static void configure(const char *donePrefix = nullptr, const char *script = nullptr, int32_t absent = 0)
{
    hts_browser_login_test_config c;
    std::memset(&c, 0, sizeof(c));
    c.size = sizeof(c);
    c.force_absent = absent;
    c.on_trace = onTrace;
    c.done_url_prefix = donePrefix;
    c.automation_script = script;
    expect(tapi->configure(&c) == HTS_BL_RESULT_OK, "configure() answers OK");
}

static void testTables()
{
    expect(qtBrowserLoginTable(2) == nullptr && qtBrowserLoginTestTable(0) == nullptr, "an unknown ABI gets no table");
    expect(api->size >= HTS_BL_API_SIZE_1 && api->abi == HTS_BROWSER_LOGIN_ABI, "the table has the ABI 1 size");
    expect(tapi->size >= HTS_BL_TEST_API_SIZE_1, "the test table has the ABI 1 size");
    char version[HTS_BL_VERSION_MAX] = "";
    expect(api->available(version, sizeof(version)) == 1 && version[0] != '\0', "available() reports a version");
    char tiny[3] = "xx";
    api->available(tiny, sizeof(tiny));
    expect(std::strlen(tiny) <= 2, "available() cuts the version to fit");

    configure(nullptr, nullptr, 1);
    Host h;
    hts_browser_login_request r = request(&h, "absent", "/home");
    int32_t res = 0;
    expect(api->available(nullptr, 0) == 0 && api->open(&r, &res) == 0 && res == HTS_BL_RESULT_NO_RUNTIME,
           "force_absent hides the runtime");
    configure();

    expect(api->open(nullptr, &res) == 0 && res == HTS_BL_RESULT_BAD_REQUEST, "a NULL request is refused");
    r.size = HTS_BL_REQUEST_SIZE_1 - 1;
    expect(api->open(&r, &res) == 0 && res == HTS_BL_RESULT_BAD_REQUEST, "a short request is refused");
    r = request(&h, "bad", "/home");
    r.on_finished = nullptr;
    expect(api->open(&r, nullptr) == 0, "a request with no on_finished is refused, with a NULL result");
    r = request(&h, "bad", "/home", 7);
    expect(api->open(&r, &res) == 0 && res == HTS_BL_RESULT_BAD_REQUEST, "an unknown profile mode is refused");
    expect(api->cookies("bad", HTS_BL_PROFILE_MEMORY, nullptr, nullptr) == HTS_BL_RESULT_BAD_REQUEST,
           "cookies() needs a callback");
    char small[1];
    expect(tapi->storage("p", HTS_BL_PROFILE_MEMORY, small, sizeof(small)) == HTS_BL_RESULT_OK && small[0] == '\0',
           "a MEMORY profile keeps no folder");
    expect(tapi->storage("/tmp/p", HTS_BL_PROFILE_KEEP, small, sizeof(small)) == HTS_BL_RESULT_TOO_SMALL,
           "storage() answers TOO_SMALL");
}

/// Logs in on profile "projA", then presses Done.
static void testDone(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "projA", "/login");
    int32_t res = 0;
    const hts_browser_login_id id = api->open(&r, &res);
    expect(id != 0 && res == HTS_BL_RESULT_OK, "open() returns an id");
    expect(h.events.isEmpty(), "open() runs no callback");
    QDialog *w = windowOf(parent);
    expect(w != nullptr && w->windowModality() == Qt::WindowModal, "the window is modal to the parent");
    expect(waitFor([&]() {
        return traced.events.contains(QString("%1:0:sid").arg(HTS_BL_EV_COOKIE));
    }), "the login cookie arrives");
    expect(parent->isEnabled(), "the parent is never disabled");
    expect(h.events.value(0) == "open", "on_open comes first, at the first pump");

    if (w != nullptr) {
        expect(waitFor([&]() {
            return w->findChild<QLineEdit *>()->text().endsWith("/home");
        }), "the address bar shows the current page");
        button(w, "Done")->click();
    }

    expect(waitFor([&]() {
        return h.finished > 0;
    }), "Done ends the session");
    expect(h.result == HTS_BL_RESULT_DONE_BUTTON && h.finished == 1, "Done gives DONE_BUTTON, once");
    expect(h.windowGoneAtEnd && windowOf(parent) == nullptr, "the window is gone before on_page");
    const QString site = base;
    const qsizetype page = h.events.indexOf("page:" + site);
    const qsizetype ua = h.events.indexOf("info:user-agent");
    const qsizetype cookie = h.events.indexOf("cookie");
    expect(page > 0 && page < ua && ua < h.events.indexOf("info:final-url")
           && h.events.indexOf("info:window-size") < cookie && cookie < h.events.indexOf("finished")
           && h.events.last() == "finished", "the end runs on_page, on_info, on_cookie, then on_finished");
    expect(h.events.count("page:" + site) == 1, "each site is reported once");
    expect(h.cookies.contains("sid") && h.httpOnly && h.hostOnly, "the HttpOnly host cookie is harvested");
    expect(traced.events.contains(QString("%1:%2:").arg(HTS_BL_EV_CLOSE).arg(HTS_BL_RESULT_DONE_BUTTON)),
           "the trace reports the close");

    api->close(id, HTS_BL_CLOSE_DISCARD);
    QCoreApplication::processEvents();
    expect(h.finished == 1, "close() on an ended id does nothing");
    expect(tapi->crash_renderer(id) == HTS_BL_RESULT_NO_SESSION, "an ended id answers NO_SESSION");
    expect(profileCookies("projA").contains("sid"), "a MEMORY profile keeps its cookies with no window open");
}

/// Checks which calls answer BUSY inside a callback, and closes a session from another thread.
static void testReentrancy(QWidget *parent)
{
    Host h;
    h.parent = parent;
    Host nested;
    nested.parent = parent;
    hts_browser_login_request nestedReq = request(&nested, "projA", "/home");
    // A run() that wrongly starts ends at once rather than hanging the test.
    nested.whenOpen = [](Host * self) {
        api->close(self->id, HTS_BL_CLOSE_DISCARD);
    };
    QStringList inside;
    h.whenOpen = [&](Host * self) {
        hts_browser_login_request again = request(&nested, "projA", "/home");
        inside << QString::number(api->run(&again)) << QString::number(api->cookies("projA", HTS_BL_PROFILE_MEMORY,
                [](void *, const hts_browser_login_cookie *) -> int32_t {
            return 1;
        }, nullptr))
               << QString::number(api->forget("projA", HTS_BL_PROFILE_MEMORY, 0))
               << QString::number(tapi->configure(nullptr)) << QString::number(tapi->screenshot(self->id, "/nonexistent.png"));
        char folder[8];
        inside << QString::number(tapi->storage("projA", HTS_BL_PROFILE_MEMORY, folder, sizeof(folder)));
        const hts_browser_login_id n = api->open(&nestedReq, nullptr);
        inside << (n != 0 && nested.events.isEmpty() ? "opened" : "not opened");
        api->close(n, HTS_BL_CLOSE_DISCARD);
    };
    hts_browser_login_request r = request(&h, "projA", "/home");
    const hts_browser_login_id id = api->open(&r, nullptr);
    expect(waitFor([&]() {
        return nested.finished > 0;
    }), "a session opened inside a callback runs, then a posted close ends it");
    const QString busy = QString::number(HTS_BL_RESULT_BUSY);
    expect(inside == (QStringList() << busy << busy << busy << busy << busy << QString::number(HTS_BL_RESULT_OK)
                      << "opened"), qPrintable("pumping calls answer BUSY inside a callback: " + inside.join(',')));
    expect(nested.result == HTS_BL_RESULT_DISCARDED && !nested.events.contains("cookie"),
           "DISCARDED delivers no cookie");

    std::thread([id]() {
        api->close(id, HTS_BL_CLOSE_HARVEST);
    }).join();
    expect(waitFor([&]() {
        return h.finished > 0;
    }), "close() from another thread ends the session");
    expect(h.result == HTS_BL_RESULT_DONE_HOST && h.cookies.contains("sid"), "close(HARVEST) harvests");

    traced.openFromTrace = true;
    Host t;
    hts_browser_login_request tr = request(&t, "projA", "/home");
    const hts_browser_login_id tid = api->open(&tr, nullptr);
    traced.openFromTrace = false;
    expect(traced.busyOpens == 1, "open() from on_trace inside open() answers BUSY");
    api->close(tid, HTS_BL_CLOSE_DISCARD);
    waitFor([&]() {
        return t.finished > 0;
    });
}

/// run() calls on_open before it pumps, and refuses a second pumping call meanwhile.
static void testRun(QWidget *parent)
{
    Host h;
    h.parent = parent;
    bool openSeen = false;
    QStringList during;
    QTimer::singleShot(0, [&]() {
        openSeen = h.events.contains("open");
        during << QString::number(api->run(nullptr)) << QString::number(api->forget("projA", HTS_BL_PROFILE_MEMORY, 0));
        api->close(h.id, HTS_BL_CLOSE_HARVEST);
    });
    hts_browser_login_request r = request(&h, "projA", "/home");
    const int32_t result = api->run(&r);
    expect(openSeen, "run() calls on_open before it pumps");
    const QString busy = QString::number(HTS_BL_RESULT_BUSY);
    expect(during == (QStringList() << busy << busy), "a pumping call inside run() answers BUSY");
    expect(result == HTS_BL_RESULT_DONE_HOST && h.finished == 1 && h.events.last() == "finished",
           "run() returns after on_finished");
}

/// The close button harvests, and a popup opens in the same window.
static void testWindowClose(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "projA", "/home");
    api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    expect(waitFor([&]() {
        return h.events.contains("open");
    }), "the window opens");

    if (w != nullptr) {
        w->close();
    }

    expect(waitFor([&]() {
        return h.finished > 0;
    }), "the close button ends the session");
    expect(h.result == HTS_BL_RESULT_DONE_WINDOW && h.cookies.contains("sid"), "the close button harvests");
}

/// Clear calls on_clear on its own session only, wipes the profile, and leaves both windows open.
static void testClear(QWidget *parent)
{
    Host a, b;
    a.parent = parent;
    b.parent = parent;
    hts_browser_login_request ra = request(&a, "projB", "/login");
    const hts_browser_login_id ia = api->open(&ra, nullptr);
    QDialog *wa = windowOf(parent);
    hts_browser_login_request rb = request(&b, "projB", "/home");
    const hts_browser_login_id ib = api->open(&rb, nullptr);
    expect(waitFor([&]() {
        return profileCookies("projB").contains("sid");
    }), "projB logs in");
    button(wa, "Clear login")->click();
    expect(a.clears == 1 && b.clears == 0 && a.cleared.contains("sid"), "only the clicked session gets on_clear");
    expect(profileCookies("projB").isEmpty(), "Clear wipes the profile");
    expect(windowOf(parent) != nullptr && a.finished == 0 && b.finished == 0, "Clear keeps the windows open");
    expect(traced.events.contains(QString("%1:0:").arg(HTS_BL_EV_CLEAR)), "the trace reports the Clear");
    api->close(ia, HTS_BL_CLOSE_DISCARD);
    api->close(ib, HTS_BL_CLOSE_DISCARD);
    waitFor([&]() {
        return a.finished > 0 && b.finished > 0;
    });
}

/// forget() discards open sessions, leaves a harvest its result, and refuses open() on its profile meanwhile.
static void testForget(QWidget *parent)
{
    Host open1, harvesting;
    open1.parent = parent;
    harvesting.parent = parent;
    int32_t reopen = HTS_BL_RESULT_NONE;
    Host late;
    open1.whenFinished = [&](Host *) {
        hts_browser_login_request again = request(&late, "projA", "/home");
        api->open(&again, &reopen);
    };
    hts_browser_login_request r1 = request(&open1, "projA", "/home");
    api->open(&r1, nullptr);
    hts_browser_login_request r2 = request(&harvesting, "projA", "/home");
    const hts_browser_login_id ih = api->open(&r2, nullptr);
    waitFor([&]() {
        return open1.events.contains("open") && harvesting.events.contains("open");
    });
    api->close(ih, HTS_BL_CLOSE_HARVEST);
    QCoreApplication::processEvents(); // takes the close from the queue, so the harvest starts
    traced.events.clear();
    expect(api->forget("projA", HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK, "forget() answers OK");
    expect(open1.finished == 1 && open1.result == HTS_BL_RESULT_DISCARDED, "forget() discards an open session");
    expect(harvesting.finished == 1 && harvesting.result == HTS_BL_RESULT_DONE_HOST,
           "forget() waits for a harvest, which keeps its result");
    expect(reopen == HTS_BL_RESULT_BUSY, "open() on a profile being forgotten answers BUSY");
    expect(traced.events.contains(QString("%1:0:projA").arg(HTS_BL_EV_PROFILE_DESTROYED)), "the profile is destroyed");
    expect(profileCookies("projA").isEmpty(), "a forgotten MEMORY profile has no cookies");
    expect(api->forget("projB", HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK, "forget() of projB answers OK");
}

/// A private profile dies with its window, and done_url_prefix with a script ends the session as DONE_BUTTON.
static void testAutomation(QWidget *parent)
{
    const QByteArray done = (base + "/done").toUtf8();
    configure(done.constData(), "if (location.pathname == '/home') location = '/done';");
    Host h;
    h.parent = parent;
    traced.events.clear();
    hts_browser_login_request r = request(&h, nullptr, "/login");
    api->open(&r, nullptr);
    expect(waitFor([&]() {
        return h.finished > 0;
    }), "the automation script reaches the done page");
    expect(h.result == HTS_BL_RESULT_DONE_BUTTON && h.cookies.contains("sid"), "done_url_prefix ends as DONE_BUTTON");
    expect(traced.events.contains(QString("%1:0:").arg(HTS_BL_EV_PROFILE_DESTROYED)),
           "a NULL MEMORY profile goes with its window");
    expect(traced.events.contains(QString("%1:200:").arg(HTS_BL_EV_NAV_DONE)), "the trace reports the HTTP status");
    configure();
}

/// A KEEP profile writes its folder, and forget() deletes it.
static void testKeep(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/profile").toUtf8();
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
    const hts_browser_login_id id = api->open(&r, nullptr);
    expect(waitFor([&]() {
        return windowOf(parent) != nullptr && windowOf(parent)->findChild<QLineEdit *>()->text().endsWith("/home");
    }), "a KEEP profile logs in");
    char where[4096];
    expect(tapi->storage(folder.constData(), HTS_BL_PROFILE_KEEP, where, sizeof(where)) == HTS_BL_RESULT_OK
           && QDir(QString::fromUtf8(where)) == QDir(QString::fromUtf8(folder)), "storage() names the folder");
    expect(tapi->screenshot(id, (tmp.path() + "/shot.png").toUtf8().constData()) == HTS_BL_RESULT_OK
           && QFile::exists(tmp.path() + "/shot.png"), "screenshot() writes a PNG");
    const int32_t forgot = api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
    expect(h.result == HTS_BL_RESULT_DISCARDED, "forget() discards the KEEP session");
    expect((forgot == HTS_BL_RESULT_OK && !QDir(QString::fromUtf8(folder)).exists()) || forgot == HTS_BL_RESULT_DEFERRED,
           "forget() deletes the folder, or defers it");
}

int main(int argc, char **argv)
{
    qInstallMessageHandler(watchWarnings);
    QApplication app(argc, argv);
    QTcpServer server;
    QObject::connect(&server, &QTcpServer::newConnection, [&server]() {
        while (QTcpSocket *s = server.nextPendingConnection()) {
            QObject::connect(s, &QTcpSocket::readyRead, s, [s]() {
                answer(s);
            });
            QObject::connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        }
    });

    if (!server.listen(QHostAddress::LocalHost)) {
        std::printf("FAIL: no local server\n");
        return 1;
    }

    base = QString("http://127.0.0.1:%1").arg(server.serverPort());
    api = qtBrowserLoginTable(HTS_BROWSER_LOGIN_ABI);
    tapi = qtBrowserLoginTestTable(HTS_BROWSER_LOGIN_ABI);
    expect(api != nullptr && tapi != nullptr, "the backend serves ABI 1");

    if (api == nullptr || tapi == nullptr) {
        return exitCode();
    }

    QWidget *parent = new QWidget();
    parent->show();
    testTables();
    configure();
    testDone(parent);
    testReentrancy(parent);
    testRun(parent);
    testWindowClose(parent);
    testClear(parent);
    testForget(parent);
    testAutomation(parent);
    testKeep(parent);
    expect(windowOf(parent) == nullptr, "no login window is left");
    tapi->configure(nullptr);
    delete parent;
    expect(!profileWarned, "no profile outlived its pages");
    std::printf("%d failure(s)\n", failures);
    return exitCode();
}
