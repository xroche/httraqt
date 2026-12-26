// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Drives the Qt WebEngine login backend through the browser-login C API, against a local server.

#include <QApplication>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMap>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QWebEngineView>
#include <QWindow>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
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
        head = "HTTP/1.1 302 Found\r\nLocation: /home\r\nSet-Cookie: sid=secret; Path=/; HttpOnly\r\n"
               "Set-Cookie: keep=1; Path=/; Max-Age=3600\r\n";
        body.clear();
    } else if (path == "/missing") {
        head = "HTTP/1.1 404 Not Found\r\nContent-Type: text/html\r\n";
    } else if (path == "/opener") {
        body = "<html><body><script>window.open('/popped');</script></body></html>";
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
    QMap<QByteArray, hts_browser_login_cookie> fields; // only the numbers stay valid
    QMap<QByteArray, QList<QByteArray>> values;        // value, domain, path
    int finished = 0;
    int32_t result = HTS_BL_RESULT_NONE;
    hts_browser_login_id id = 0;
    QWidget *parent = nullptr;
    bool windowGoneAtPage = true;
    int clears = 0;
    QList<QByteArray> cleared;
    std::function<void(Host *)> whenOpen;
    std::function<void(Host *, const char *)> whenInfo;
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
        h->windowGoneAtPage = false;
    }

    return 1;
}

static void HTS_BL_CALL onInfo(void *ctx, const char *key, const char *)
{
    Host *h = static_cast<Host *>(ctx);
    h->events << QString("info:") + key;

    if (h->whenInfo) {
        h->whenInfo(h, key);
    }
}

static int32_t HTS_BL_CALL onCookie(void *ctx, const hts_browser_login_cookie *c)
{
    Host *h = static_cast<Host *>(ctx);
    h->events << "cookie";
    h->cookies << c->name;
    h->fields.insert(c->name, *c);
    h->values.insert(c->name, QList<QByteArray>() << c->value << c->domain << c->path);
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

/// The API's parent: the native window, as a host outside Qt would pass it.
static void *nativeOf(QWidget *w)
{
    return w == nullptr ? nullptr : reinterpret_cast<void *>(w->winId());
}

static hts_browser_login_request request(Host *h, const char *profile, const char *path,
        int32_t mode = HTS_BL_PROFILE_MEMORY)
{
    // Kept for the whole run, so an earlier request's URL stays valid.
    static QList<QByteArray> urls;
    urls.append((base + path).toUtf8());
    hts_browser_login_request r;
    std::memset(&r, 0, sizeof(r));
    r.size = sizeof(r);
    r.profile_mode = mode;
    r.parent = nativeOf(h->parent);
    r.url = urls.last().constData();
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

static bool finishedWith(Host &h, int32_t result)
{
    return waitFor([&]() {
        return h.finished > 0;
    }) && h.finished == 1 && h.result == result;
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

static QString traceOf(int32_t event, int32_t status = 0, const QString &detail = QString())
{
    return QString("%1:%2:%3").arg(event).arg(status).arg(detail);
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

    configure(/*donePrefix=*/nullptr, /*script=*/nullptr, /*absent=*/1);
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

    // "/tmp/p" is 6 bytes, so it needs 7 with its NUL.
    char exact[7];
    expect(tapi->storage("/tmp/p", HTS_BL_PROFILE_KEEP, exact, sizeof(exact) - 1) == HTS_BL_RESULT_TOO_SMALL,
           "storage() answers TOO_SMALL one byte short");
    expect(tapi->storage("/tmp/p", HTS_BL_PROFILE_KEEP, exact, sizeof(exact)) == HTS_BL_RESULT_OK
           && QByteArray(exact) == QDir::toNativeSeparators("/tmp/p").toUtf8(), "storage() fills an exact buffer");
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
    expect(w != nullptr && w->windowModality() == Qt::WindowModal, "the window is a child of the native parent");
    expect(waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_COOKIE, 0, "sid"));
    }), "the login cookie arrives");
    expect(QApplication::activeModalWidget() == w && parent->isEnabled(),
           "the window blocks the parent through modality, not setEnabled(false)");
    expect(h.events.value(0) == "open", "on_open comes first, at the first pump");

    if (w != nullptr) {
        expect(waitFor([&]() {
            return w->findChild<QLineEdit *>()->text().endsWith("/home");
        }), "the address bar shows the current page");
        button(w, "Done")->click();
    }

    expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON), "Done gives DONE_BUTTON, once");
    expect(h.windowGoneAtPage && windowOf(parent) == nullptr, "the window is gone before on_page");
    expect(QApplication::activeModalWidget() == nullptr, "the parent is free again at the end");
    const QString site = base;
    const qsizetype page = h.events.indexOf("page:" + site);
    const qsizetype ua = h.events.indexOf("info:user-agent");
    const qsizetype cookie = h.events.indexOf("cookie");
    expect(page > 0 && page < ua && ua < h.events.indexOf("info:final-url")
           && h.events.indexOf("info:window-size") < cookie && cookie < h.events.indexOf("finished")
           && h.events.last() == "finished", "the end runs on_page, on_info, on_cookie, then on_finished");
    expect(h.events.count("page:" + site) == 1, "each site is reported once");

    const hts_browser_login_cookie sid = h.fields.value("sid");
    expect(h.cookies.contains("sid") && h.values.value("sid") == (QList<QByteArray>() << "secret" << "127.0.0.1" << "/"),
           "the cookie's value, domain and path are harvested");
    expect(sid.size == sizeof(hts_browser_login_cookie), "the cookie carries its size");
    expect(sid.http_only == 1 && sid.host_only == 1 && sid.secure == 0 && sid.expires == -1, "the cookie's flags");
    expect(sid.same_site == HTS_BL_SAMESITE_UNKNOWN && h.fields.value("keep").same_site == HTS_BL_SAMESITE_UNKNOWN,
           "same_site is unknown on Qt");
    const int64_t now = QDateTime::currentSecsSinceEpoch();
    expect(h.fields.value("keep").expires > now + 3000 && h.fields.value("keep").expires <= now + 3600 + 60,
           "a Max-Age cookie expires when it says");
    expect(traced.events.contains(traceOf(HTS_BL_EV_CLOSE, HTS_BL_RESULT_DONE_BUTTON)), "the trace reports the close");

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
    expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST), "close() from another thread ends the session");
    expect(h.cookies.contains("sid"), "close(HARVEST) harvests");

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
        during << QString::number(api->run(nullptr)) << QString::number(api->forget("projA", HTS_BL_PROFILE_MEMORY, 0))
               << QString::number(api->cookies("projA", HTS_BL_PROFILE_MEMORY, [](void *, const hts_browser_login_cookie *)
                                  -> int32_t {
            return 1;
        }, nullptr))
               << QString::number(tapi->screenshot(h.id, "/nonexistent.png"));
        api->close(h.id, HTS_BL_CLOSE_HARVEST);
    });
    hts_browser_login_request r = request(&h, "projA", "/home");
    const int32_t result = api->run(&r);
    expect(openSeen, "run() calls on_open before it pumps");
    const QString busy = QString::number(HTS_BL_RESULT_BUSY);
    expect(during == (QStringList() << busy << busy << busy << busy),
           qPrintable("a pumping call inside run() answers BUSY: " + during.join(',')));
    expect(result == HTS_BL_RESULT_DONE_HOST && h.finished == 1 && h.events.last() == "finished",
           "run() returns after on_finished");
}

/// The close button and Escape harvest as DONE_WINDOW.
static void testWindowClose(QWidget *parent)
{
    for (const bool escape : {
                false, true
            }) {
        Host h;
        h.parent = parent;
        hts_browser_login_request r = request(&h, "projA", "/home");
        api->open(&r, nullptr);
        QDialog *w = windowOf(parent);
        expect(waitFor([&]() {
            return h.events.contains("open");
        }), "the window opens");

        if (w != nullptr && escape) {
            QKeyEvent key(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QApplication::sendEvent(w, &key);
        } else if (w != nullptr) {
            w->close();
        }

        expect(finishedWith(h, HTS_BL_RESULT_DONE_WINDOW), escape ? "Escape gives DONE_WINDOW" : "the close button gives DONE_WINDOW");
        expect(h.cookies.contains("sid"), "closing the window harvests");
    }
}

/// A popup opens in the login window itself.
static void testPopup(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "projA", "/opener");
    api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    expect(w != nullptr && waitFor([&]() {
        return w->findChild<QLineEdit *>()->text().endsWith("/popped");
    }), "the popup loads in the login window");
    expect(parent->findChildren<QDialog *>("BrowserLoginWindow").size() == 1, "a popup opens no second window");
    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "the popup session ends");
}

/// Clear calls on_clear on its own session only, wipes the profile, and leaves both windows open.
static void testClear(QWidget *parent)
{
    Host a, b;
    a.parent = parent;
    b.parent = parent;
    hts_browser_login_request ra = request(&a, "projB", "/login");
    const hts_browser_login_id ia = api->open(&ra, nullptr);
    hts_browser_login_request rb = request(&b, "projB", "/home");
    const hts_browser_login_id ib = api->open(&rb, nullptr);
    QDialog *wb = windowOf(parent);
    expect(waitFor([&]() {
        return profileCookies("projB").contains("sid");
    }), "projB logs in");
    button(wb, "Clear login")->click();
    expect(b.clears == 1 && a.clears == 0 && b.cleared.contains("sid"), "only the clicked session gets on_clear");
    expect(profileCookies("projB").isEmpty(), "Clear wipes the profile");
    expect(windowOf(parent) != nullptr && a.finished == 0 && b.finished == 0, "Clear keeps the windows open");
    expect(traced.events.contains(traceOf(HTS_BL_EV_CLEAR)), "the trace reports the Clear");
    api->close(ia, HTS_BL_CLOSE_DISCARD);
    api->close(ib, HTS_BL_CLOSE_DISCARD);
    waitFor([&]() {
        return a.finished > 0 && b.finished > 0;
    });
}

/// forget() discards open sessions, leaves a harvest its result, and refuses open() on its profile meanwhile.
static void testForget(QWidget *parent)
{
    Host stillOpen, harvesting;
    stillOpen.parent = parent;
    harvesting.parent = parent;
    int32_t reopen = HTS_BL_RESULT_NONE;
    Host late;
    stillOpen.whenFinished = [&](Host *) {
        hts_browser_login_request again = request(&late, "projA", "/home");
        api->open(&again, &reopen);
    };
    hts_browser_login_request r1 = request(&stillOpen, "projA", "/home");
    api->open(&r1, nullptr);
    hts_browser_login_request r2 = request(&harvesting, "projA", "/home");
    const hts_browser_login_id ih = api->open(&r2, nullptr);
    waitFor([&]() {
        return stillOpen.events.contains("open") && harvesting.events.contains("open");
    });
    api->close(ih, HTS_BL_CLOSE_HARVEST);
    QCoreApplication::processEvents(); // takes the close from the queue, so the harvest starts
    traced.events.clear();
    expect(api->forget("projA", HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK, "forget() answers OK");
    expect(stillOpen.finished == 1 && stillOpen.result == HTS_BL_RESULT_DISCARDED, "forget() discards an open session");
    expect(harvesting.finished == 1 && harvesting.result == HTS_BL_RESULT_DONE_HOST,
           "forget() waits for a harvest, which keeps its result");
    expect(reopen == HTS_BL_RESULT_BUSY, "open() on a profile being forgotten answers BUSY");
    expect(traced.events.contains(traceOf(HTS_BL_EV_PROFILE_DESTROYED, 0, "projA")), "the profile is destroyed");
    expect(profileCookies("projA").isEmpty(), "a forgotten MEMORY profile has no cookies");
    expect(api->forget("projB", HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK, "forget() of projB answers OK");
}

/// NULL and "" share one default MEMORY profile, and a script reaching done_url_prefix ends as DONE_BUTTON.
static void testDefaultProfile(QWidget *parent)
{
    // The prefix is percent-encoded, while QUrl shows the path decoded.
    const QByteArray done = (base + "/caf%C3%A9").toUtf8();
    configure(done.constData(), "if (location.pathname == '/home') location = '/caf%C3%A9';");
    Host h;
    h.parent = parent;
    traced.events.clear();
    hts_browser_login_request r = request(&h, nullptr, "/login");
    api->open(&r, nullptr);
    expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON), "an encoded done_url_prefix ends the session as DONE_BUTTON");
    expect(h.cookies.contains("sid"), "the done page harvests");
    expect(traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200)), "the trace reports the HTTP status");
    configure();

    expect(!traced.events.contains(traceOf(HTS_BL_EV_PROFILE_DESTROYED)), "the default profile outlives its window");
    expect(profileCookies(nullptr).contains("sid") && profileCookies("").contains("sid"),
           "NULL and \"\" name the same default profile");
    Host second;
    second.parent = parent;
    hts_browser_login_request r2 = request(&second, "", "/home");
    api->open(&r2, nullptr);
    waitFor([&]() {
        return second.events.contains("open");
    });
    api->close(second.id, HTS_BL_CLOSE_HARVEST);
    expect(finishedWith(second, HTS_BL_RESULT_DONE_HOST) && second.cookies.contains("sid"),
           "a second default session shares the login");
    expect(api->forget(nullptr, HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK
           && traced.events.contains(traceOf(HTS_BL_EV_PROFILE_DESTROYED)), "forget(NULL) drops the default profile");
    expect(profileCookies("").isEmpty(), "the default profile has no cookies after forget(NULL)");
}

/// on_page lists the sites that answered, HTTP errors included, and no site that never answered.
static void testSites(QWidget *parent)
{
    Host h;
    h.parent = parent;
    traced.events.clear();
    hts_browser_login_request r = request(&h, "sites", "/missing");
    api->open(&r, nullptr);
    expect(waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 404));
    }), "the trace reports a 404");
    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED) && h.events.contains("page:" + base), "a site answering 404 counts");

    // Port 1 refuses the connection.
    Host gone;
    gone.parent = parent;
    hts_browser_login_request rg = request(&gone, "sites", "");
    rg.url = "http://127.0.0.1:1/";
    traced.events.clear();
    api->open(&rg, nullptr);
    expect(waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, -1));
    }), "the refused load ends");
    api->close(gone.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(gone, HTS_BL_RESULT_DISCARDED), "the refused session ends");
    expect(gone.events.filter("page:").isEmpty(), "a site that never answered is not reported");
    api->forget("sites", HTS_BL_PROFILE_MEMORY, 0);
}

/// Destroying the parent ends an open session as BROWSER_GONE, and leaves a harvest its result.
static void testParentGone()
{
    for (const bool harvesting : {
                false, true
            }) {
        QWidget *parent = new QWidget();
        parent->show();
        Host h;
        h.parent = parent;
        hts_browser_login_request r = request(&h, "gone", "/login");
        api->open(&r, nullptr);
        expect(waitFor([&]() {
            return traced.events.contains(traceOf(HTS_BL_EV_COOKIE, 0, "sid")) && h.events.contains("open");
        }), "the session logs in");

        if (harvesting) {
            button(windowOf(parent), "Done")->click();
        }

        h.parent = nullptr;
        delete parent;

        if (harvesting) {
            expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON) && h.cookies.contains("sid"),
                   "a parent destroyed during a harvest leaves its result");
        } else {
            expect(finishedWith(h, HTS_BL_RESULT_BROWSER_GONE) && h.cookies.isEmpty(),
                   "a parent destroyed during a session ends it as BROWSER_GONE");
        }

        traced.events.clear();
    }

    api->forget("gone", HTS_BL_PROFILE_MEMORY, 0);
}

/// open(FRESH) from on_info inside the page's crash signal wipes the profile once that signal returned.
static void testFreshInsideSignal(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/fresh").toUtf8();
    Host a, b;
    a.parent = parent;
    b.parent = parent;
    int32_t freshResult = HTS_BL_RESULT_NONE;
    a.whenInfo = [&](Host *, const char *key) {
        if (std::strcmp(key, "renderer-crash") == 0 && freshResult == HTS_BL_RESULT_NONE) {
            hts_browser_login_request rb = request(&b, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
            api->open(&rb, &freshResult);
        }
    };
    hts_browser_login_request ra = request(&a, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
    const hts_browser_login_id ia = api->open(&ra, nullptr);
    expect(waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_COOKIE, 0, "sid")) && a.events.contains("open");
    }), "the KEEP session logs in");
    traced.events.clear();
    tapi->crash_renderer(ia);
    expect(waitFor([&]() {
        return b.events.contains("open") && profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).isEmpty();
    }), "open(FRESH) inside the crash signal opens, then wipes the profile");
    expect(freshResult == HTS_BL_RESULT_OK && a.finished == 0, "the crashed session stays open");
    // Not loaded: the crashed page reloads chrome://crash, which kills the renderer both pages share.
    expect(windowOf(parent) != nullptr && windowOf(parent)->findChild<QWebEngineView *>() != nullptr,
           "the window opened during the wipe gets its page");
    api->close(ia, HTS_BL_CLOSE_DISCARD);
    api->close(b.id, HTS_BL_CLOSE_DISCARD);
    expect(waitFor([&]() {
        return a.finished > 0 && b.finished > 0;
    }), "both sessions end");
    api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

/// A KEEP profile keeps its login after the window, and forget() deletes its folder.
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
    api->close(id, HTS_BL_CLOSE_HARVEST);
    QCoreApplication::processEvents(); // takes the close from the queue, so the harvest starts
    Host fresh;
    hts_browser_login_request rf = request(&fresh, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
    int32_t freshResult = HTS_BL_RESULT_NONE;
    expect(api->open(&rf, &freshResult) == 0 && freshResult == HTS_BL_RESULT_BUSY,
           "open(FRESH) during a harvest of its profile answers BUSY");
    expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST) && h.cookies.contains("keep"), "the harvest keeps its cookies");
    expect(profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).contains("keep") && QDir(folder).exists(),
           "a KEEP profile keeps its login and its folder");

    Host again;
    again.parent = parent;
    hts_browser_login_request ra = request(&again, folder.constData(), "/home", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    waitFor([&]() {
        return again.events.contains("open");
    });
    const int32_t forgot = api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
    expect(again.result == HTS_BL_RESULT_DISCARDED, "forget() discards the KEEP session");
    expect((forgot == HTS_BL_RESULT_OK && !QDir(QString::fromUtf8(folder)).exists()) || forgot == HTS_BL_RESULT_DEFERRED,
           "forget() deletes the folder, or defers it");
}

/// A parent that is a native window and no Qt widget gets the login window as a transient child.
static void testForeignParent()
{
    QWindow native;
    native.create();
    Host h;
    hts_browser_login_request r = request(&h, "foreign", "/home");
    r.parent = reinterpret_cast<void *>(native.winId());
    api->open(&r, nullptr);
    QDialog *w = nullptr;

    for (QWidget *top : QApplication::topLevelWidgets()) {
        if (top->objectName() == "BrowserLoginWindow" && top->isVisible()) {
            w = static_cast<QDialog *>(top);
        }
    }

    // The offscreen platform has no foreign windows, so there the window opens with no parent.
    const bool foreign = QGuiApplication::platformName() != "offscreen";
    expect(w != nullptr && w->windowHandle() != nullptr
           && (w->windowHandle()->transientParent() != nullptr) == foreign
           && (w->windowModality() == Qt::WindowModal) == foreign, "a foreign parent gets a transient modal window");
    waitFor([&]() {
        return h.events.contains("open");
    });
    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "the foreign-parent session ends");
    api->forget("foreign", HTS_BL_PROFILE_MEMORY, 0);
}

/// run() returns once the application exits, rather than spinning. QCoreApplication stays exiting until exec().
static void testRunAppExit(QWidget *parent)
{
    std::atomic<bool> returned{false};
    std::thread watchdog([&returned]() {
        for (int i = 0; i < 600 && !returned; i++) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        if (!returned) {
            std::printf("FAIL: run() never returned after the application exited\n");
            std::fflush(stdout);
            std::_Exit(1);
        }
    });
    Host h;
    h.parent = parent;
    // Inside a callback, so the quit teardown leaves the session to run().
    h.whenOpen = [](Host *) {
        QCoreApplication::exit(0);
    };
    hts_browser_login_request r = request(&h, "exit", "/home");
    const int32_t result = api->run(&r);
    returned = true;
    watchdog.join();
    expect(result == HTS_BL_RESULT_DISCARDED && h.finished == 1, "run() ends its session once the application exits");
}

/// Quitting the application ends open sessions and deletes the profiles.
static void testQuitTeardown(QApplication &app, QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "quit", "/home");
    api->open(&r, nullptr);
    traced.events.clear();
    // Not quit(), whose close event the login window would turn into a harvest.
    QTimer::singleShot(0, &app, []() {
        QCoreApplication::exit(0);
    });
    app.exec();
    expect(h.finished == 1 && h.result == HTS_BL_RESULT_DISCARDED, "quitting discards an open session");
    expect(traced.events.contains(traceOf(HTS_BL_EV_PROFILE_DESTROYED, 0, "quit")), "quitting deletes the profiles");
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
    testPopup(parent);
    testClear(parent);
    testForget(parent);
    testDefaultProfile(parent);
    testSites(parent);
    testParentGone();
    testFreshInsideSignal(parent);
    testKeep(parent);
    testForeignParent();
    testRunAppExit(parent);
    testQuitTeardown(app, parent);
    expect(windowOf(parent) == nullptr, "no login window is left");
    tapi->configure(nullptr);
    delete parent;
    expect(!profileWarned, "no profile outlived its pages");
    std::printf("%d failure(s)\n", failures);
    return exitCode();
}
