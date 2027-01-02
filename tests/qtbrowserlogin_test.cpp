// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Drives the Qt WebEngine login backend through the browser-login C API, against a local server.

#include <QAbstractEventDispatcher>
#include <QAction>
#include <QApplication>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QDialog>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QGesture>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QLibraryInfo>
#include <QLineEdit>
#include <QInputMethodEvent>
#include <QMainWindow>
#include <QMap>
#include <QMimeData>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QOperatingSystemVersion>
#include <QMouseEvent>
#include <QNetworkCookie>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QWheelEvent>
#include <QWebEngineCookieStore>
#include <QWebEngineLoadingInfo>
#include <QWebEngineNewWindowRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include <QWindow>
#include <QtTest/QTest>
#if __has_include(<QtTest/qtestwheel.h>)
#include <QtTest/qtestwheel.h>
#define PLATFORM_WHEEL
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <functional>
#include <memory>
#include <thread>
#include <type_traits>
#include <vector>
#include "check.h"
#include "tabstop.h"
#include "qtbrowserlogin.h"

static const hts_browser_login_api *api = nullptr;
static const hts_browser_login_test_api *tapi = nullptr;
static QString base;
static bool profileWarned = false;
#ifdef Q_OS_MACOS
static bool blockByFilter = true;
#else
static bool blockByFilter = false;
#endif
static QByteArray echoedCookie;
static int echoes = 0;
static int hangs = 0;
static int onces = 0;
static QPointer<QTcpSocket> hung;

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
    const QByteArray request = s->readAll();
    const QByteArray path = request.split(' ').value(1).split('?').value(0);
    QByteArray head = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n";
    QByteArray body = "<html><body>ok</body></html>";

    // "/once" loads the first time, then hangs, so going back to it stays pending.
    if (path == "/hang" || (path == "/once" && onces++ > 0)) {
        hangs++;
        hung = s;
        return;
    }

    if (path == "/once") {
        head += "Cache-Control: no-store\r\n";
    } else if (path == "/hop") {
        head = "HTTP/1.1 302 Found\r\nLocation: /hang\r\n";
        body.clear();
    } else if (path == "/tomyapp") {
        head = "HTTP/1.1 302 Found\r\nLocation: myapp://cb\r\n";
        body.clear();
    } else if (path == "/stuck") {
        body = "<html><body><img src=/hang></body></html>";
    } else if (path == "/rewrite") {
        // The image never answers, so the page is still loading when its script changes the URL.
        body = "<html><body><img src=/hang><script>history.replaceState(null, '', '/after');</script></body></html>";
    } else if (path == "/login") {
        head = "HTTP/1.1 302 Found\r\nLocation: /home\r\nSet-Cookie: sid=secret; Path=/; HttpOnly\r\n"
               "Set-Cookie: keep=1; Path=/; Max-Age=3600\r\n";
        body.clear();
    } else if (path == "/change") {
        head += "Set-Cookie: sid=other; Path=/; HttpOnly\r\n";
    } else if (path == "/short") {
        head += "Set-Cookie: short=1; Path=/; Max-Age=3\r\n";
    } else if (path == "/logout") {
        head += "Set-Cookie: sid=; Path=/; Max-Age=0\r\n";
    } else if (path == "/jsdel") {
        body = "<html><body><script>document.cookie = 'keep=; Path=/; Max-Age=0';</script></body></html>";
    } else if (path == "/missing") {
        head = "HTTP/1.1 404 Not Found\r\nContent-Type: text/html\r\n";
    } else if (path == "/opener") {
        // The popup is on another host, and opens a popup of its own.
        body = "<html><body><script>window.open(location.protocol + '//localhost:' + location.port + '/nest');</script></body></html>";
    } else if (path == "/nest") {
        body = "<html><body><script>window.open('/popped');</script></body></html>";
    } else if (path == "/signin") {
        // The page waits for the popup's answer, as a popup sign-in does.
        body = "<html><body><script>window.addEventListener('message', function(e) {"
               " location = '/home?' + e.data; }); window.open(location.protocol + '//localhost:' + location.port + '/auth', 'auth',"
               " 'width=300,height=200');</script></body></html>";
    } else if (path == "/blanksignin") {
        // As msal-browser does, the popup opens blank and gets its address after an await.
        body = "<html><body><script>window.addEventListener('message', function(e) {"
               " location = '/home?' + e.data; }); var w = window.open('about:blank', 'auth', 'width=300,height=200');"
               " setTimeout(function() { w.location = location.protocol + '//localhost:' + location.port + '/auth'; }, 300);"
               "</script></body></html>";
    } else if (path == "/auth") {
        body = "<html><body><script>if (window.opener) { window.opener.postMessage('signed', '*'); }"
               " window.close();</script></body></html>";
    } else if (path == "/popnav") {
        // The popup tries to go to the address in its query, then names the page it is on.
        body = "<html><body><script>location = location.search.substring(1);"
               " setTimeout(function() { document.title = 'stayed'; }, 1000);</script></body></html>";
    } else if (path == "/navopener") {
        body = "<html><body><script>window.open('/popnav?data:text/html,pwn');</script></body></html>";
    } else if (path == "/badopener") {
        // No bad popup shows a window. Chromium hands the javascript: one over as about:blank.
        body = "<html><head><title>ok</title></head><body><script>window.open('data:text/html,<title>pwn</title>');"
               " window.open(\"javascript:document.title='pwn'\"); window.open('about:blank');"
               " setTimeout(function() { window.open('/popped?' + document.title); }, 1000);</script></body></html>";
    } else if (path == "/alert") {
        body = "<html><body><script>alert('hi');</script></body></html>";
    } else if (path == "/alertpop") {
        body = "<html><body><script>window.open('/alert');</script></body></html>";
    } else if (path == "/storage") {
        // The title is "QUERY:empty" on a first visit, then "QUERY:set".
        body = "<html><body><script>document.title = location.search.substring(1) + ':'"
               " + (localStorage.getItem('k') || 'empty'); localStorage.setItem('k', 'set');</script></body></html>";
    } else if (path == "/echo-cookie") {
        echoedCookie.clear();

        for (const QByteArray &line : request.split('\n')) {
            if (line.toLower().startsWith("cookie:")) {
                echoedCookie = line.mid(7).trimmed();
            }
        }

        echoes++;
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
    bool insideOpen = false;
    int clears = 0;
    QList<QByteArray> cleared;
    QMap<QByteArray, QByteArray> info;
    std::function<void(Host *)> whenOpen;
    std::function<void(Host *, const char *)> whenInfo;
    std::function<void(Host *)> whenClear;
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

static void HTS_BL_CALL onInfo(void *ctx, const char *key, const char *value)
{
    Host *h = static_cast<Host *>(ctx);
    h->events << QString("info:") + key;
    h->info.insert(key, value);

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

    if (h->whenClear) {
        h->whenClear(h);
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

/// Returns the native window, as non-Qt hosts pass.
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

/// Does W's focus sit in its page view?
static bool viewFocused(QDialog *w)
{
    QWebEngineView *view = w == nullptr ? nullptr : w->findChild<QWebEngineView *>();
    QWidget *f = w == nullptr ? nullptr : w->focusWidget();
    return view != nullptr && f != nullptr && (f == view || view->isAncestorOf(f));
}

// Names the focus chain after @p from, for a failed focus check.
static QString focusChainAfter(QWidget *from)
{
    QStringList names;

    for (QWidget *w = from->nextInFocusChain(); w != nullptr && w != from && names.size() < 8; w = w->nextInFocusChain()) {
        names << QString("%1(%2,policy %3%4)").arg(w->metaObject()->className(), w->objectName()).arg(int(w->focusPolicy()))
              .arg(w->isVisibleTo(from->window()) ? "" : ",hidden");
    }

    return names.join(" -> ");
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
    QElapsedTimer sinceDrop; // restarted when a profile goes
};

static Trace traced;
/// Just under profileCloseMs in qtbrowserlogin.cpp.
const int profileCloseMinMs = 150;

static void HTS_BL_CALL onTrace(void *, hts_browser_login_id, int32_t event, const char *, int32_t status,
                                const char *detail)
{
    traced.events << QString("%1:%2:%3").arg(event).arg(status).arg(detail == nullptr ? "" : detail);

    if (event == HTS_BL_EV_PROFILE_DESTROYED) {
        traced.sinceDrop.start();
    }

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

    // The root resolves to itself, unlike /tmp on macOS. Windows adds the drive.
    const QByteArray want = QDir::toNativeSeparators(QDir("/p").absolutePath()).toUtf8();
    std::vector<char> exact(static_cast<size_t>(want.size()) + 1);
    expect(tapi->storage("/p", HTS_BL_PROFILE_KEEP, exact.data(), exact.size() - 1) == HTS_BL_RESULT_TOO_SMALL,
           "storage() answers TOO_SMALL one byte short");
    expect(tapi->storage("/p", HTS_BL_PROFILE_KEEP, exact.data(), exact.size()) == HTS_BL_RESULT_OK
           && QByteArray(exact.data()) == want, "storage() fills an exact buffer");
}

static int parentClicks = 0;

/// Clicks the parent's probe button through its native window. Returns how many clicks the parent got.
static int clickParent(QWidget *parent)
{
    const int before = parentClicks;
    const QPointF at(10, 10);

    for (const QEvent::Type type : {
                QEvent::MouseButtonPress, QEvent::MouseButtonRelease
            }) {
        QMouseEvent e(type, at, at, parent->mapToGlobal(at), Qt::LeftButton,
                      type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(parent->windowHandle(), &e);
    }

    return parentClicks - before;
}

/// Clicks the parent's probe button directly, as a platform that skips the window may. Returns the clicks it got.
static int clickParentButton(QWidget *parent)
{
    const int before = parentClicks;
    QPushButton *probe = parent->findChild<QPushButton *>("probe");
    const QPointF at(5, 5);

    for (const QEvent::Type type : {
                QEvent::MouseButtonPress, QEvent::MouseButtonRelease
            }) {
        QMouseEvent e(type, at, probe->mapToGlobal(at), Qt::LeftButton,
                      type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(probe, &e);
    }

    return parentClicks - before;
}

/// Counts the key presses and wheel turns that reach a widget of one window.
class InputCounter : public QObject
{
    public:
        explicit InputCounter(QWidget *window) : top(window)
        {
            qApp->installEventFilter(this);
        }

        int keys = 0;
        int wheels = 0;

    protected:
        bool eventFilter(QObject *o, QEvent *e) override
        {
            if (o->isWidgetType() && static_cast<QWidget *>(o)->window() == top) {
                keys += e->type() == QEvent::KeyPress ? 1 : 0;
                wheels += e->type() == QEvent::Wheel ? 1 : 0;
            }

            return false;
        }

    private:
        QWidget *top;
};

static InputCounter *parentInput = nullptr;

/// Sends a key press and a wheel turn to the parent's native window, as the platform does, since Qt applies
/// window modality there. Returns how many of the two reached it.
static int keyAndWheelParent(QWidget *parent)
{
    const int keys = parentInput->keys;
    const int wheels = parentInput->wheels;
    const QPointF at(10, 10);
    QTest::keyClick(parent->windowHandle(), Qt::Key_A);
#ifdef PLATFORM_WHEEL
    QTest::wheelEvent(parent->windowHandle(), at, QPoint(0, 120));
#else
    // Window modality ignores a wheel sent this way, so only filter runs send it.
    QWheelEvent wheel(at, parent->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);

    if (blockByFilter || windowOf(parent) == nullptr) {
        QApplication::sendEvent(parent->windowHandle(), &wheel);
    }

#endif
    return (parentInput->keys > keys ? 1 : 0) + (parentInput->wheels > wheels ? 1 : 0);
}

/// Logs in on profile "projA", then presses Done.
static void testDone(QWidget *parent)
{
    Host h;
    h.parent = parent;
    QAction *shortcut = new QAction("shortcut", parent);
    shortcut->setShortcut(QKeySequence("Ctrl+J"));
    shortcut->setShortcutContext(Qt::ApplicationShortcut);
    parent->addAction(shortcut);
    int fired = 0;
    QObject::connect(shortcut, &QAction::triggered, shortcut, [&fired]() {
        fired++;
    });
    // Returns how often Ctrl+J fired, or -1 when the parent is not active within MS, as a macOS CI runner may refuse.
    const auto pressShortcut = [parent, &fired](int ms = 5000) {
        parent->activateWindow();
        const bool active = waitFor([parent]() {
            return QApplication::activeWindow() == parent;
        }, ms);

        if (!active) {
            std::fprintf(stderr, "SKIP: the parent is not active, so its shortcut is not tested\n");
            return -1;
        }

        const int before = fired;
        QKeyEvent e(QEvent::KeyPress, Qt::Key_J, Qt::ControlModifier);
        QApplication::sendEvent(parent, &e);
        return fired - before;
    };
    expect(pressShortcut() != 0, "the parent's shortcut works before the login");
    hts_browser_login_request r = request(&h, "projA", "/login");
    r.on_help = [](void *, hts_browser_login_id) {};
    int32_t res = 0;
    traced.events.clear();
    const hts_browser_login_id id = api->open(&r, &res);
    expect(id != 0 && res == HTS_BL_RESULT_OK, "open() returns an id");
    expect(h.events.isEmpty(), "open() runs no callback");
    QDialog *w = windowOf(parent);
    expect(w != nullptr && w->isWindow()
           && w->windowModality() == (blockByFilter ? Qt::NonModal : Qt::WindowModal)
           && w->windowHandle() != nullptr && w->windowHandle()->transientParent() == parent->windowHandle(),
           "the window is a top-level window, transient for the native parent, and window-modal except under the filter");
    expect(waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_COOKIE, 0, "sid"));
    }), "the login cookie arrives");
    QCoreApplication::processEvents();
    expect(parent->isEnabled() && clickParent(parent) == 0, "the parent takes no click, yet is not disabled");
    expect(keyAndWheelParent(parent) == 0, "the parent takes no key and no wheel");

    // Qt applies window modality before the widgets, so a click sent straight to one is for the filter only.
    if (blockByFilter) {
        expect(clickParentButton(parent) == 0, "a click sent straight to the parent's button is dropped");
    }

    expect(h.events.value(0) == "open", "on_open comes first, at the first pump");

    if (w != nullptr) {
        expect(waitFor([&]() {
            return w->findChild<QLineEdit *>()->text().endsWith("/home");
        }), "the address bar shows the current page");
        // The site is recorded once the page loaded, which may come after the address bar changed.
        expect(waitFor([&]() {
            return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200));
        }), "the page loads");
        QPushButton *done = button(w, "Done");
        QPushButton *help = button(w, "Help");
        expect(done != nullptr && help != nullptr && help->isVisibleTo(w) && nextTabStop(done) == help
               && done->geometry().right() < help->geometry().left(), "Help comes after Done, on screen and for Tab");
        done->click();
        expect(!w->isVisible() && h.finished == 0, "Done hides the window at once");
        // A wait shorter than the settle, so the session cannot end during it.
        const bool clicked = clickParent(parent) != 0;
        const int presses = pressShortcut(100);
        expect(!clicked && presses <= 0 && h.finished == 0,
               "the parent takes no click and no shortcut between Done and on_finished");
    }

    expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON), "Done gives DONE_BUTTON, once");
    expect(h.windowGoneAtPage && windowOf(parent) == nullptr, "the window is gone before on_page");
    expect(clickParent(parent) == 1, "the parent takes a click again at the end");
    expect(keyAndWheelParent(parent) == 2, "the parent takes a key and a wheel again at the end");
    expect(clickParentButton(parent) == 1, "the parent's button takes a click again at the end");
    expect(pressShortcut() != 0, "the parent's shortcut works again at the end");
    delete shortcut;
    const QString site = base;
    const qsizetype page = h.events.indexOf("page:" + site);
    const qsizetype ua = h.events.indexOf("info:user-agent");
    const qsizetype url = h.events.indexOf("info:final-url");
    const qsizetype size = h.events.indexOf("info:window-size");
    const qsizetype cookie = h.events.indexOf("cookie");
    expect(page > 0 && page < ua && ua < url && url < size && size < cookie && cookie < h.events.indexOf("finished")
           && h.events.last() == "finished", "the end runs on_page, on_info, on_cookie, then on_finished");
    expect(h.events.count("page:" + site) == 1, "each site is reported once");

    const hts_browser_login_cookie sid = h.fields.value("sid");
    expect(h.cookies.contains("sid") && h.values.value("sid") == (QList<QByteArray>() << "secret" << "127.0.0.1" << "/"),
           "the cookie's value, domain and path are harvested");
    expect(sid.size == sizeof(hts_browser_login_cookie), "the cookie carries its size");
    expect(sid.http_only == 1 && sid.host_only == 1 && sid.secure == 0 && sid.expires == -1, "the cookie's flags");
    expect(h.fields.value("keep").http_only == 0, "a script-readable cookie is not http_only");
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

/// Done before the first page commits, with or without a CLEAR, reports the start address.
static void testDoneBeforeCommit(QWidget *parent, bool clear)
{
    Host h;
    h.parent = parent;
    traced.events.clear();
    const int before = hangs;
    // The start address redirects, so the pending page and the start address differ.
    hts_browser_login_request r = request(&h, "hang", "/hop");
    api->open(&r, nullptr);
    expect(waitFor([&]() {
        return windowOf(parent) != nullptr && h.events.contains("open") && hangs > before;
    }), "the window opens on a page that never answers");
    QDialog *w = windowOf(parent);

    if (w != nullptr) {
        // Typed text is no page, so it must not become the final address.
        if (clear) {
            w->findChild<QLineEdit *>()->setText(base + "/hang?typed");
            button(w, "Clear login")->click();
            expect(waitFor([&]() {
                return hangs > before + 1;
            }), "Clear reloads a page that never answers");
        }

        expect(!hung.isNull(), "control: a request still hangs at Done");

        // A page that loads or fails after Done does not count either, so it ends while the harvest is held.
        traced.events.clear();
        qtBrowserLoginHoldSettle(true);
        button(w, "Done")->click();

        if (!hung.isNull()) {
            if (!clear) {
                hung->write("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nContent-Length: 2\r\n"
                            "Connection: close\r\n\r\nok");
                hung->flush();
            }

            hung->disconnectFromHost();
        }

        const QString late = clear ? traceOf(HTS_BL_EV_NAV_DONE, -1) : traceOf(HTS_BL_EV_NAV_DONE, 200);
        const bool ended = waitFor([&]() {
            return traced.events.contains(late);
        });
        expect(ended, qPrintable("control: the late load ends before the session, trace " + traced.events.join(" | ")));
        expect(h.finished == 0, "control: a held harvest does not end the session");
        qtBrowserLoginHoldSettle(false);
    }

    expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON), "Done ends the session before the page commits");
    expect(h.info.value("final-url") == (base + "/hop").toUtf8(),
           qPrintable("Done before a page commits reports the start address, got "
                      + QString::fromUtf8(h.info.value("final-url"))));
    api->forget("hang", HTS_BL_PROFILE_MEMORY, 0);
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
    expect(nested.info.value("final-url") == (base + "/home").toUtf8(),
           qPrintable("a session discarded before its page loaded reports the URL it opened, got "
                      + QString::fromUtf8(nested.info.value("final-url"))));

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
    QObject scope; // cancels the timer before the captures go away
    QTimer::singleShot(0, &scope, [&]() {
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

    expect(viewFocused(w), "the page has the focus");

    if (w != nullptr) {
        QKeyEvent key(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QApplication::sendEvent(w, &key);
        expect(!waitFor([&]() {
            return !w->isVisible() || h.finished != 0;
        }, 800), "Escape keeps the login open, as in WinHTTrack");
        w->close();
    }

    expect(w != nullptr && !w->isVisible() && h.finished == 0, "closing hides the window at once");
    expect(finishedWith(h, HTS_BL_RESULT_DONE_WINDOW), "the close button gives DONE_WINDOW");
    expect(h.cookies.contains("sid"), "closing the window harvests");
}

static void testViewSizeAndCloseMode(QWidget *parent)
{
    for (const int32_t mode : {
                HTS_BL_CLOSE_HARVEST, 7
            }) {
        Host h;
        h.parent = parent;
        traced.events.clear();
        hts_browser_login_request r = request(&h, "sized", "/login");
        r.width = 640;
        r.height = 480;
        const hts_browser_login_id id = api->open(&r, nullptr);
        QDialog *w = windowOf(parent);
        QWebEngineView *view = w == nullptr ? nullptr : w->findChild<QWebEngineView *>();
        expect(waitFor([&]() {
            return h.events.contains("open") && traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200));
        }), "the sized window opens");
        expect(view != nullptr && view->size() == QSize(640, 480) && w->height() > 480,
               "width and height size the web view, not the window");
        api->close(id, mode);

        if (mode == HTS_BL_CLOSE_HARVEST) {
            QCoreApplication::processEvents();
            expect(w != nullptr && !w->isVisible() && h.finished == 0, "a host harvest hides the window at once");
            expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST) && h.info.value("window-size") == "640x480",
                   "window-size reports the web view's size");
        } else {
            expect(finishedWith(h, HTS_BL_RESULT_BAD_REQUEST) && h.cookies.isEmpty(),
                   "close() with an unknown mode ends the session as BAD_REQUEST, with no harvest");
        }

        // An open session must not outlive H.
        api->close(id, HTS_BL_CLOSE_DISCARD);
        waitFor([&]() {
            return h.finished > 0;
        });
    }

    api->forget("sized", HTS_BL_PROFILE_MEMORY, 0);
}

/// A status text that wraps to several lines must not shrink the web view.
static void testStatusKeepsViewSize(QWidget *parent)
{
    Host h;
    h.parent = parent;
    traced.events.clear();
    const QByteArray crash = QByteArray("The page crashed. ").repeated(30);
    const char *texts[HTS_BL_TEXT_CRASH + 1] = {};
    texts[HTS_BL_TEXT_CRASH] = crash.constData();
    hts_browser_login_request r = request(&h, "statussize", "/login");
    r.width = 640;
    r.height = 400;
    r.texts = texts;
    r.text_count = HTS_BL_TEXT_CRASH + 1;
    const hts_browser_login_id id = api->open(&r, nullptr);
    expect(waitFor([&]() {
        return h.events.contains("open") && traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200));
    }), "the status session opens");
    expect(tapi->crash_renderer(id) == HTS_BL_RESULT_OK, "crash_renderer() kills the renderer");
    expect(waitFor([&]() {
        return h.info.contains("renderer-crash");
    }), "the crash is reported");
    api->close(id, HTS_BL_CLOSE_HARVEST);
    const bool harvested = finishedWith(h, HTS_BL_RESULT_DONE_HOST);
    const QByteArray size = h.info.value("window-size");
    expect(harvested && size == "640x400", qPrintable("a wrapped status text keeps the web view's size, got " + QString::fromUtf8(size)));
    api->close(id, HTS_BL_CLOSE_DISCARD);
    api->forget("statussize", HTS_BL_PROFILE_MEMORY, 0);
}

/// Returns the views of the popup windows that W shows.
static QList<QWebEngineView *> shownPopups(QWidget *w)
{
    QList<QWebEngineView *> views;

    for (QWidget *p : w == nullptr ? QList<QWidget *>() : w->findChildren<QWidget *>("BrowserLoginPopup")) {
        if (p->isVisible()) {
            views << p->findChild<QWebEngineView *>();
        }
    }

    return views;
}

/// Returns the view of the first popup window that W shows, or null.
static QWebEngineView *popupView(QWidget *w)
{
    const QList<QWebEngineView *> views = shownPopups(w);
    return views.isEmpty() ? nullptr : views.first();
}

/// Returns the shown popup view of W on PATH, or null.
static QWebEngineView *popupOn(QWidget *w, const QString &path)
{
    for (QWebEngineView *v : shownPopups(w)) {
        if (v != nullptr && v->url().path() == path) {
            return v;
        }
    }

    return nullptr;
}

/// A web address dropped on the page opens a popup, and a file: address opens nothing.
static void testFileDrop(QWidget *parent)
{
    Host h;
    h.parent = parent;
    traced.events.clear();
    hts_browser_login_request r = request(&h, "filedrop", "/dropzone");
    const hts_browser_login_id id = api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    QWebEngineView *view = w == nullptr ? nullptr : w->findChild<QWebEngineView *>();
    expect(view != nullptr && waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200));
    }), "the drop page loads");

    if (view != nullptr) {
        QList<QUrl> asked;
        const QMetaObject::Connection watch = QObject::connect(view->page(), &QWebEnginePage::newWindowRequested, view, [&asked](QWebEngineNewWindowRequest & n) {
            asked << n.requestedUrl();
        });
        const auto drop = [view](const QUrl & url) {
            QMimeData mime;
            mime.setUrls({url});
            const QPoint at = view->rect().center();
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0) // Qt 6.12 adds the QPointF constructor and deprecates the QPoint one
            QDragEnterEvent enter(QPointF(at), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
#else
            QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
#endif
            QApplication::sendEvent(view, &enter);
            QDropEvent dropped(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(view, &dropped);
        };
        const QUrl web(QString::fromUtf8(r.url).replace("/dropzone", "/change"));
        drop(web);
        expect(waitFor([&]() {
            return popupOn(w, "/change") != nullptr;
        }), "a dropped web address opens in a popup");
        const QUrl file = QUrl::fromLocalFile(QDir::currentPath());
        drop(file);
        expect(waitFor([&]() {
            return asked.contains(file);
        }), "the dropped file: address asks for a window");
        waitFor([]() {
            return false;
        }, 1000);
        expect(w->findChildren<QWidget *>("BrowserLoginPopup").size() == 1 && view->url().path() == "/dropzone",
               "the login window opens no file: address, even hidden");
        QObject::disconnect(watch);
    }

    api->close(id, HTS_BL_CLOSE_DISCARD);
    finishedWith(h, HTS_BL_RESULT_DONE_HOST);
    api->forget("filedrop", HTS_BL_PROFILE_MEMORY, 0);
}

static void testPopup(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "projA", "/opener");
    api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    expect(w != nullptr && waitFor([&]() {
        return popupOn(w, "/nest") != nullptr && popupOn(w, "/popped") != nullptr;
    }), "the popup and its own popup load in windows of their own");
    expect(shownPopups(w).size() == 2, qPrintable(QString("two popup windows show, got %1").arg(shownPopups(w).size())));
    expect(w != nullptr && !w->findChild<QLineEdit *>()->text().endsWith("/popped"), "the login page stays in place");
    expect(parent->findChildren<QDialog *>("BrowserLoginWindow").size() == 1, "a popup opens no second login window");
    // Clear deletes the profile's pages, so it must take the popup's page too.
    button(w, "Clear login")->click();
    expect(waitFor([&]() {
        return w->findChildren<QWidget *>("BrowserLoginPopup").isEmpty();
    }, 10000), "Clear closes the popup window");
    expect(waitFor([&]() {
        QWebEngineView *n = popupOn(w, "/nest");
        return w->findChild<QLineEdit *>()->text().endsWith("/opener") && n != nullptr && !n->page()->isLoading()
               && popupOn(w, "/popped") != nullptr;
    }), "the reloaded login page opens its popup again");
    api->close(h.id, HTS_BL_CLOSE_HARVEST);
    expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST), "the popup session ends");
    const QString other = QString(base).replace("127.0.0.1", "localhost");
    expect(h.events.contains("page:" + other),
           qPrintable("the popup's host is reported, got " + h.events.filter("page:").join(',')));
    expect(parent->findChildren<QWidget *>("BrowserLoginPopup").isEmpty(), "the popup window ends with the session");
}

/// Counts the Show events of widgets named NAME. A polling loop can miss a window that shows and closes at once.
class ShowCounter : public QObject
{
    public:
        explicit ShowCounter(const char *objectName) : name(objectName)
        {
            qApp->installEventFilter(this);
        }

        int shown = 0;

    protected:
        bool eventFilter(QObject *o, QEvent *e) override
        {
            shown += e->type() == QEvent::Show && o->objectName() == name ? 1 : 0;
            return false;
        }

    private:
        QString name;
};

/// A sign-in popup from PATH answers its opener through window.opener, then closes itself.
static void testPopupSignIn(QWidget *parent, const char *path)
{
    Host h;
    h.parent = parent;
    ShowCounter popups("BrowserLoginPopup");
    hts_browser_login_request r = request(&h, "popsign", path);
    api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    expect(w != nullptr && waitFor([&]() {
        return w->findChild<QLineEdit *>()->text().endsWith("/home?signed");
    }), "the opener gets the popup's answer");
    expect(waitFor([&]() {
        return w->findChildren<QWidget *>("BrowserLoginPopup").isEmpty();
    }, 10000), "window.close() closes the popup");
    expect(popups.shown > 0, qPrintable(QString("control: the sign-in page opened a popup window, from ") + path));
    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "the sign-in session ends");
    const QString other = QString(base).replace("127.0.0.1", "localhost");
    expect(h.events.contains("page:" + other),
           qPrintable("the closed popup's host is reported, got " + h.events.filter("page:").join(',')));
    api->forget("popsign", HTS_BL_PROFILE_MEMORY, 0);
}

/// A popup cannot later navigate away from web pages. This checks that Chromium itself refuses it.
static void testPopupStaysOnWeb(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "popnav", "/navopener");
    api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    expect(w != nullptr && waitFor([&]() {
        QWebEngineView *v = popupView(w);
        return v != nullptr && v->title() == "stayed";
    }), "control: the popup page runs");
    QWebEngineView *v = popupView(w);
    expect(v != nullptr && v->url().path() == "/popnav",
           qPrintable("the popup stays on its web page, got " + (v != nullptr ? v->url().toString() : QString())));
    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "the popnav session ends");
    api->forget("popnav", HTS_BL_PROFILE_MEMORY, 0);
}

/// A popup to anything but a web page shows no window.
static void testBadPopup(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "badpopup", "/badopener");
    api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    // The page title rides in the last popup's query, so "ok" means the javascript: popup ran nothing.
    expect(w != nullptr && waitFor([&]() {
        QWebEngineView *v = popupView(w);
        return v != nullptr && v->url().path() == "/popped";
    }), "control: a web popup still opens after the refused ones");
    QWebEngineView *v = popupView(w);
    expect(v != nullptr && v->url().query() == "ok",
           qPrintable("a javascript: popup runs nothing in the login page, got " + (v != nullptr ? v->url().toString() : QString())));
    const QList<QWidget *> all = w != nullptr ? w->findChildren<QWidget *>("BrowserLoginPopup") : QList<QWidget *>();
    const qsizetype shown = shownPopups(w).size();
    expect(shown == 1, qPrintable(QString("only the web popup shows a window, got %1").arg(shown)));
    expect(all.size() > shown, "control: a refused popup exists but stays hidden");

    for (QWidget *p : all) {
        QWebEngineView *pv = p->findChild<QWebEngineView *>();
        const QUrl u = pv != nullptr ? pv->url() : QUrl();
        expect(u.isEmpty() || u.toString() == "about:blank" || u.scheme() == "http",
               qPrintable("a popup holds only a web or blank page, got " + u.toString()));
    }

    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "the bad popup session ends");
    api->forget("badpopup", HTS_BL_PROFILE_MEMORY, 0);
}

/// Returns the JavaScript dialog boxes under ROOT. Qt deletes each box when its dialog returns.
static QList<QMessageBox *> jsDialogs(QWidget *root)
{
    return root->findChildren<QMessageBox *>();
}

/// Is O, or one of its ancestors, in OBJS?
static bool within(QObject *o, const QList<QPointer<QObject>> &objs)
{
    for (; o != nullptr; o = o->parent()) {
        if (objs.contains(QPointer<QObject>(o))) {
            return true;
        }
    }

    return false;
}

static bool allGone(const QList<QPointer<QObject>> &objs)
{
    return std::all_of(objs.begin(), objs.end(), [](const QPointer<QObject> &o) {
        return o.isNull();
    });
}

/// Ends every box under ROOT still open after a while, so a failing case cannot hang.
struct BoxRescue {
    QTimer timer;

    BoxRescue(QWidget *root, const QString &what)
    {
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &timer, [root, what]() {
            const QList<QMessageBox *> boxes = jsDialogs(root);
            expect(boxes.isEmpty(), qPrintable("no alert box is left open" + what));

            for (QMessageBox *m : boxes) {
                m->reject();
            }
        });
        timer.start(30000);
    }
};

/// ACT runs inside PATH's first alert() box, and drops the pages. ENDS tells whether it ends the login.
static void testAlertThen(QWidget *parent, const char *path, const char *what,
                          const std::function<void(Host &, QDialog *)> &act, bool ends)
{
    const QString about = QString(", after ") + what;
    std::fprintf(stderr, "CASE: %s\n", what);
    const bool warnedBefore = profileWarned;
    profileWarned = false;
    BoxRescue rescue(parent, about);
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "alert", path);
    api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    QList<QPointer<QObject>> dropped;
    QPointer<QMessageBox> held;
    QTimer answer;
    // Answers the boxes of the pages that replace the dropped ones.
    QObject::connect(&answer, &QTimer::timeout, &answer, [&]() {
        for (QMessageBox *m : jsDialogs(parent)) {
            if (m != held && m->isVisible() && !within(m, dropped)) {
                m->accept();
            }
        }
    });
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &poll, [&]() {
        const QList<QMessageBox *> boxes = jsDialogs(parent);

        if (boxes.isEmpty()) {
            return;
        }

        // This runs inside the box's loop, so the box's page stays in its dialog until it returns.
        poll.stop();
        held = boxes.first();
        QList<QPointer<QWidget>> windows;
        QList<QPointer<QObject>> popups;
        QList<QPointer<QWebEnginePage>> pages;
        QPointer<QWebEngineProfile> web;

        if (ends) {
            windows << w;
        }

        for (QWidget *pop : w->findChildren<QWidget *>("BrowserLoginPopup")) {
            windows << pop;
            popups << pop;
        }

        for (QWebEngineView *v : w->findChildren<QWebEngineView *>()) {
            dropped << v << v->page();
            pages << v->page();

            if (!ends) {
                web = v->page()->profile();
            }
        }

        for (const QPointer<QWidget> &x : windows) {
            dropped << x.data();
        }

        if (!web.isNull()) {
            dropped << web.data();
        }

        // A harvest closes the popups at once, but the login window only once it ends.
        const bool popupBox = within(held, popups);
        answer.start(50);
        act(h, w);
        int finishedAtClose = -1;
        expect(waitFor([&]() {
            if (finishedAtClose < 0 && (held.isNull() || !held->isVisible())) {
                finishedAtClose = h.finished;
            }

            return finishedAtClose >= 0;
        }, 5000), qPrintable("the backend closes the alert box" + about));
        expect(!ends || popupBox || finishedAtClose > 0,
               qPrintable("the alert box closes only once the login ended" + about));
        expect(std::none_of(dropped.begin(), dropped.end(), [](const QPointer<QObject> &o) {
            return o.isNull();
        }), qPrintable("control: the dropped objects wait for the alert to return" + about));
        expect(std::none_of(windows.begin(), windows.end(), [](const QPointer<QWidget> &x) {
            return x->isVisible();
        }), qPrintable("the dropped window and popups are hidden" + about));

        for (const QPointer<QWebEnginePage> &pg : pages) {
            emit pg->renderProcessTerminated(QWebEnginePage::CrashedTerminationStatus, 1);
        }

        if (!web.isNull()) {
            web->cookieStore()->setCookie(QNetworkCookie("dropped", "1"), QUrl(base));
        }

        waitFor([]() {
            return false;
        }, 1000);
        expect(!h.info.contains("renderer-crash"), qPrintable("a dropped page's signals run no handler" + about));
        // On macOS, the waits above may eat the wake-up that ends the box's loop.
        QCoreApplication::eventDispatcher()->interrupt();
    });
    poll.start(50);
    expect(waitFor([&]() {
        return !dropped.isEmpty();
    }), qPrintable("control: the page shows an alert box" + about));
    expect(waitFor([&]() {
        return allGone(dropped);
    }, 10000), qPrintable("the dropped objects are deleted once the alert returns" + about));

    if (h.finished == 0) {
        api->close(h.id, HTS_BL_CLOSE_DISCARD);
    }

    expect(waitFor([&]() {
        return h.finished > 0 && jsDialogs(parent).isEmpty();
    }), qPrintable("the login ends" + about));
    answer.stop();

    if (!ends) {
        expect(!profileCookies("alert").contains("dropped"), qPrintable("a dropped profile's cookies stay out of the jar" + about));
    }

    api->forget("alert", HTS_BL_PROFILE_MEMORY, 0);
    expect(!profileWarned, qPrintable("no profile outlived its pages" + about));
    profileWarned = profileWarned || warnedBefore;
}

/// While another page's alert is up, open() after forget() gets new storage, and the old folders stay deleted.
static void testForgetInAlert(QWidget *parent, bool clear)
{
    const QString what = clear ? "forget() after a Clear during an alert" : "forget() during an alert";
    std::fprintf(stderr, "CASE: %s\n", what.toUtf8().constData());
    BoxRescue rescue(parent, ", after " + what);
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/inalert").toUtf8();
    Host a, b, y;
    a.parent = b.parent = y.parent = parent;
    hts_browser_login_request ra = request(&a, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    QDialog *wa = windowOf(parent);
    QWebEngineView *v = wa == nullptr ? nullptr : wa->findChild<QWebEngineView *>();
    expect(v != nullptr && waitFor([&]() {
        return wa->findChild<QLineEdit *>()->text().endsWith("/home");
    }), "a KEEP session logs in");

    if (v == nullptr) {
        return;
    }

    // A dialog on another session keeps the forgotten profile alive for as long as the test holds it.
    hts_browser_login_request ry = request(&y, "alertholder", "/alert");
    api->open(&ry, nullptr);
    QPointer<QWebEngineProfile> oldWeb = v->page()->profile();
    const QString oldName = oldWeb->storageName();
    const QString oldPath = oldWeb->persistentStoragePath();
    QString newName, newPath;
    bool forgot = false;
    int32_t forgotRes = -1, openRes = -1;
    bool opened = false;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &poll, [&]() {
        const QList<QMessageBox *> boxes = jsDialogs(parent);

        if (boxes.isEmpty()) {
            return;
        }

        poll.stop();
        QMessageBox *held = boxes.first();

        if (clear) {
            button(wa, "Clear login")->click();
        }

        forgotRes = api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 0);
        forgot = true;

        // Only open()'s erase of the waiting folder deletes this file.
        if (forgotRes == HTS_BL_RESULT_DEFERRED) {
            QDir().mkpath(QString::fromUtf8(folder));
            QFile planted(QString::fromUtf8(folder) + "/planted");
            expect(planted.open(QIODevice::WriteOnly), "control: a file is planted in the waiting folder");
        }

        expect(!oldWeb.isNull(), "control: the forgotten profile lives until the alert returns");
        hts_browser_login_request rb = request(&b, folder.constData(), "/home", HTS_BL_PROFILE_KEEP);
        opened = api->open(&rb, &openRes) != 0;
        QDialog *wb = opened ? windowOf(parent) : nullptr;
        QWebEngineView *vb = wb == nullptr ? nullptr : wb->findChild<QWebEngineView *>();

        if (vb != nullptr) {
            newName = vb->page()->profile()->storageName();
            newPath = vb->page()->profile()->persistentStoragePath();
        }

        // Held past the delayed erase, so only an erase after the alert passes.
        QTimer::singleShot(2 * qtBrowserLoginStaleDeleteMs, held, [held]() {
            held->accept();
        });
    });
    poll.start(50);
    expect(waitFor([&]() {
        return forgot;
    }), "control: the page shows an alert box");
    // The live profile can still write the folder, so forget() may defer, and open() erases the folder again or answers BUSY.
    const bool deferred = forgotRes == HTS_BL_RESULT_DEFERRED;
    expect(forgotRes == HTS_BL_RESULT_OK || deferred, "forget() during an alert answers OK or DEFERRED");
    expect(opened || (deferred && openRes == HTS_BL_RESULT_BUSY),
           "a profile opened during an alert opens, or is BUSY while the forgotten folder waits");

    if (opened) {
        expect(!newName.isEmpty() && newName != oldName && newPath != oldPath,
               "a profile opened during an alert gets its own storage, not the forgotten one's");
    }

    expect(waitFor([&]() {
        return oldWeb.isNull();
    }, 10000), "the forgotten profile is deleted once the alert returns");
    // Chromium writes the folder again as the profile goes.
    expect(waitFor([&]() {
        return !QDir(oldPath).exists();
    }, 5000), "the forgotten profile's folder is deleted");
    waitFor([]() {
        return false;
    }, 2 * qtBrowserLoginStaleDeleteMs);
    const QStringList left = QDir(QString::fromUtf8(folder)).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    // A BUSY open() still erased what it could, the planted file included.
    const QStringList kept = opened ? QStringList{QFileInfo(newPath).fileName()} : QStringList();
    expect(!QDir(oldPath).exists() && left == kept,
           qPrintable("the forgotten profile's folders stay deleted, left: " + left.join(", ")));

    if (opened) {
        expect(!newPath.isEmpty() && QDir(newPath).exists(), "the new profile keeps its folder");
        api->close(b.id, HTS_BL_CLOSE_DISCARD);
    }

    api->close(y.id, HTS_BL_CLOSE_DISCARD);
    expect(waitFor([&]() {
        return a.finished > 0 && (!opened || b.finished > 0) && y.finished > 0;
    }), "the sessions end");
    api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

static void testAlerts(QWidget *parent)
{
    const auto discard = [](Host & h, QDialog *) {
        api->close(h.id, HTS_BL_CLOSE_DISCARD);
    };
    // A discard leaves no box to answer, so these keep the platform's own boxes.
    // No Qt timer fires inside a native macOS alert, so these cannot act there.
    if (QOperatingSystemVersion::currentType() != QOperatingSystemVersion::MacOS) {
        testAlertThen(parent, "/alert", "a host discard during a native alert", discard, true);
        testAlertThen(parent, "/alertpop", "a host discard during a popup's native alert", discard, true);
    }

    // A native macOS box runs its own loop, where no test timer may answer it.
    const bool native = !QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    const auto harvest = [](Host & h, QDialog *) {
        api->close(h.id, HTS_BL_CLOSE_HARVEST);
    };
    const auto clear = [](Host &, QDialog * w) {
        button(w, "Clear login")->click();
    };
    testAlertThen(parent, "/alert", "a host discard during an alert", discard, true);
    testAlertThen(parent, "/alert", "a host harvest during an alert", harvest, true);
    testAlertThen(parent, "/alert", "a Clear during an alert", clear, false);
    testAlertThen(parent, "/alertpop", "a host discard during a popup's alert", discard, true);
    testAlertThen(parent, "/alertpop", "a host harvest during a popup's alert", harvest, true);
    testAlertThen(parent, "/alertpop", "a Clear during a popup's alert", clear, false);
    testForgetInAlert(parent, false);
    testForgetInAlert(parent, true);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, !native);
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
    QCoreApplication::processEvents(); // starts the harvest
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

static void visit(QDialog *w, const QString &path)
{
    w->findChild<QLineEdit *>()->setText(base + path);
    button(w, "Go")->click();
}

static QList<QByteArray> cookiePairs(const char *profile)
{
    QList<QByteArray> pairs;
    api->cookies(profile, HTS_BL_PROFILE_MEMORY, [](void *ctx, const hts_browser_login_cookie * c) -> int32_t {
        static_cast<QList<QByteArray> *>(ctx)->append(QByteArray(c->name) + "=" + c->value);
        return 1;
    }, &pairs);
    return pairs;
}

static void visitAndSettle(QDialog *w, const QString &path)
{
    traced.events.clear();
    visit(w, path);
    waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200));
    });
    waitFor([]() {
        return false;
    }, 1000);
}

/// Opens PATH, waits for it to load, runs STEP in the window, then returns the final URL Done reports.
static QByteArray finalAfter(QWidget *parent, const char *path, const std::function<void(QDialog *)> &step)
{
    Host h;
    h.parent = parent;
    traced.events.clear();
    hts_browser_login_request r = request(&h, "history", path);
    api->open(&r, nullptr);
    expect(waitFor([&]() {
        return windowOf(parent) != nullptr && traced.events.contains(traceOf(HTS_BL_EV_NAV_START));
    }), "the history window opens");
    QDialog *w = windowOf(parent);

    if (w != nullptr) {
        step(w);
        button(w, "Done")->click();
    }

    expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON), "the history session ends with Done");

    if (!hung.isNull()) {
        hung->disconnectFromHost();
    }

    api->forget("history", HTS_BL_PROFILE_MEMORY, 0);
    return h.info.value("final-url");
}

/// Waits for a load that ends with STATUS.
static bool loaded(int32_t status = 200)
{
    return waitFor([status]() {
        return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, status));
    });
}

/// Goes to a port that refuses the connection, and waits for the failure.
static void refuse(QDialog *w)
{
    traced.events.clear();
    w->findChild<QLineEdit *>()->setText("http://127.0.0.1:1/");
    button(w, "Go")->click();
    expect(loaded(-1), "control: the refused load ends");
}

/// The final URL is the last page committed or failed, never a pending load.
static void testFinalUrlIsLastPage(QWidget *parent)
{
    const QByteArray pending = finalAfter(parent, "/home", [](QDialog * w) {
        expect(loaded(), "the first page loads");
        const int before = hangs;
        visit(w, "/hang");
        expect(waitFor([before]() {
            return hangs > before;
        }), "control: the second page hangs");
    });
    expect(pending == (base + "/home").toUtf8(), qPrintable("a pending load is not the final URL, got " + QString::fromUtf8(pending)));

    const QByteArray scheme = finalAfter(parent, "/home", [](QDialog * w) {
        expect(loaded(), "the first page loads");
        auto stopped = std::make_shared<bool>(false);
        QObject::connect(w->findChild<QWebEngineView *>()->page(), &QWebEnginePage::loadingChanged, w,
        [stopped](const QWebEngineLoadingInfo & li) {
            *stopped = *stopped || li.status() == QWebEngineLoadingInfo::LoadStoppedStatus;
        });
        visit(w, "/tomyapp");
        expect(waitFor([stopped]() {
            return *stopped;
        }), "control: the redirect to an unknown scheme stops the load");
    });
    expect(scheme == (base + "/home").toUtf8(), qPrintable("a refused scheme is not the final URL, got " + QString::fromUtf8(scheme)));

    const QByteArray failed = finalAfter(parent, "/home", [](QDialog * w) {
        expect(loaded(), "the first page loads");
        refuse(w);
    });
    expect(failed == "http://127.0.0.1:1/", qPrintable("a failed load after a page is the final URL, got " + QString::fromUtf8(failed)));

    const QByteArray again = finalAfter(parent, "/home", [](QDialog * w) {
        expect(loaded(), "the first page loads");
        refuse(w);
        traced.events.clear();
        visit(w, "/home");
        expect(loaded(), "control: the first page loads again");
    });
    expect(again == (base + "/home").toUtf8(),
           qPrintable("the same page loaded after a failure is the final URL, got " + QString::fromUtf8(again)));

    const QByteArray stuck = finalAfter(parent, "/home", [](QDialog * w) {
        expect(loaded(), "the first page loads");
        const int before = hangs;
        visit(w, "/stuck");
        expect(waitFor([w, before]() {
            return hangs > before && w->findChild<QWebEngineView *>()->url().path() == "/stuck";
        }), "control: the second page shows while its image hangs");
    });
    expect(stuck == (base + "/stuck").toUtf8(),
           qPrintable("a page still loading an image is the final URL, got " + QString::fromUtf8(stuck)));

    onces = 0;
    const QByteArray back = finalAfter(parent, "/once", [](QDialog * w) {
        expect(loaded(), "the first page loads");
        traced.events.clear();
        visit(w, "/b");
        expect(loaded(), "the second page loads");
        const int before = hangs;
        w->findChild<QWebEngineView *>()->page()->runJavaScript("history.back()");
        expect(waitFor([before]() {
            return hangs > before;
        }), "control: going back hangs");
    });
    expect(back == (base + "/b").toUtf8(), qPrintable("a pending back is not the final URL, got " + QString::fromUtf8(back)));

    onces = 0;
    const QByteArray pendingRevisit = finalAfter(parent, "/once", [](QDialog * w) {
        expect(loaded(), "the first page loads");
        refuse(w);
        const int before = hangs;
        visit(w, "/hang");
        expect(waitFor([before]() {
            return hangs > before;
        }), "control: the second page hangs");
        visit(w, "/once");
        expect(waitFor([before]() {
            return hangs > before + 1;
        }), "control: the first page hangs when loaded again");
    });
    expect(pendingRevisit == "http://127.0.0.1:1/",
           qPrintable("a pending load of an earlier page is not the final URL, got " + QString::fromUtf8(pendingRevisit)));

    const int before = hangs;
    const QByteArray rewritten = finalAfter(parent, "/rewrite", [before](QDialog * w) {
        expect(waitFor([w, before]() {
            return hangs > before && w->findChild<QWebEngineView *>()->url().path() == "/after";
        }), "control: the script changes the URL while the image hangs");
    });
    expect(rewritten == (base + "/after").toUtf8(),
           qPrintable("a history change during a load is the final URL, got " + QString::fromUtf8(rewritten)));
}

/// A request with no address reports an empty final URL, even once its BLANK page loaded.
static void testNoAddress(QWidget *parent, bool blank)
{
    Host h;
    h.parent = parent;
    traced.events.clear();
    hts_browser_login_request r = request(&h, "noaddress", "");
    r.url = nullptr;
    const hts_browser_login_id id = api->open(&r, nullptr);

    if (blank) {
        expect(waitFor([&]() {
            return windowOf(parent) != nullptr && traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, -1));
        }), "control: the blank page loads");
    }

    api->close(id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "a session with no address ends");
    expect(h.info.contains("final-url") && h.info.value("final-url").isEmpty(),
           qPrintable("a request with no address reports an empty final URL, got "
                      + QString::number(h.events.count("info:final-url")) + " "
                      + QString::fromUtf8(h.info.value("final-url"))));
    api->forget("noaddress", HTS_BL_PROFILE_MEMORY, 0);
}

static void testCookieChanges(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "changes", "/login");
    api->open(&r, nullptr);
    expect(waitFor([&]() {
        return cookiePairs("changes").contains("keep=1") && cookiePairs("changes").contains("sid=secret");
    }), "the login cookies arrive");
    QDialog *w = windowOf(parent);

    if (w != nullptr) {
        visitAndSettle(w, "/login");
        expect(cookiePairs("changes").contains("sid=secret"), "a cookie set again unchanged stays");
        visitAndSettle(w, "/change");
        expect(cookiePairs("changes").contains("sid=other") && !cookiePairs("changes").contains("sid=secret"),
               "a cookie set again with a new value takes it");
        visitAndSettle(w, "/logout");
        expect(!cookiePairs("changes").join(' ').contains("sid="), "a cookie the server deletes goes");
        visitAndSettle(w, "/jsdel");
        expect(!cookiePairs("changes").join(' ').contains("keep="), "a cookie a script deletes goes");
    }

    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    finishedWith(h, HTS_BL_RESULT_DISCARDED);
    api->forget("changes", HTS_BL_PROFILE_MEMORY, 0);
}

/// A cookie that expired in the browser reaches neither cookies() nor the harvest.
static void testExpiredCookie(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "expired", "/short");
    api->open(&r, nullptr);
    expect(waitFor([&]() {
        return profileCookies("expired").contains("short");
    }), "the short-lived cookie arrives");
    waitFor([]() {
        return false;
    }, 4000);
    expect(!profileCookies("expired").contains("short"), "cookies() drops an expired cookie");
    api->close(h.id, HTS_BL_CLOSE_HARVEST);
    expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST) && !h.cookies.contains("short"),
           "the harvest drops an expired cookie");
    api->forget("expired", HTS_BL_PROFILE_MEMORY, 0);
}

/// Clear forgets the sites visited before it, whose cookies it deleted.
static void testClearForgetsSites(QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "clearsites", "/home");
    api->open(&r, nullptr);
    QDialog *w = windowOf(parent);
    const QString other = QString(base).replace("127.0.0.1", "localhost");

    if (w != nullptr) {
        visitAndSettle(w, "/home");
        traced.events.clear();
        w->findChild<QLineEdit *>()->setText(other + "/home");
        button(w, "Go")->click();
        expect(waitFor([&]() {
            return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200));
        }), "the second host answers");
        traced.events.clear();
        button(w, "Clear login")->click();
        expect(waitFor([&]() {
            return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200));
        }), "Clear reloads the page");
        expect(viewFocused(w), "the rebuilt page has the focus");
        QPushButton *done = button(w, "Done");
        QWebEngineView *view = w->findChild<QWebEngineView *>();
        // Qt 6.8 puts the page in a child of the view.
        const auto tabToPage = [&]() {
            QWidget *next = done != nullptr ? nextTabStop(done) : nullptr;
            return view != nullptr && next != nullptr && (next == view || view->isAncestorOf(next) || next == view->focusProxy());
        };
        // The rebuilt page may join the focus chain after Clear returns.
        const bool toPage = waitFor(tabToPage, 5000);
        expect(toPage, "Tab goes from Done to the page");

        if (!toPage && done != nullptr) {
            std::printf("  focus chain after Done: %s\n", qPrintable(focusChainAfter(done)));
        }
    }

    api->close(h.id, HTS_BL_CLOSE_HARVEST);
    expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST), "the session ends");
    expect(h.events.filter("page:") == QStringList("page:" + other),
           qPrintable("on_page lists only the site visited after Clear, got " + h.events.filter("page:").join(',')));
    expect(h.info.value("final-url") == (other + "/home").toUtf8(),
           qPrintable("final-url is the last page, got " + QString::fromUtf8(h.info.value("final-url"))));
    api->forget("clearsites", HTS_BL_PROFILE_MEMORY, 0);
}

/// The final URL stays encoded, so the crawl starts on the page the browser showed.
static void testFinalUrlEncoded(QWidget *parent)
{
    Host h;
    h.parent = parent;
    traced.events.clear();
    hts_browser_login_request r = request(&h, "encoded", "/caf%C3%A9%20x?q=a%2Fb");
    api->open(&r, nullptr);
    expect(waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200));
    }), "the encoded page loads");
    QDialog *w = windowOf(parent);

    if (w != nullptr) {
        button(w, "Done")->click();
    }

    expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON), "Done ends the session");
    expect(h.info.value("final-url") == (base + "/caf%C3%A9%20x?q=a%2Fb").toUtf8(),
           qPrintable("final-url keeps its encoding, got " + QString::fromUtf8(h.info.value("final-url"))));
    api->forget("encoded", HTS_BL_PROFILE_MEMORY, 0);
}

/// A missing helper process makes the backend refuse, where Qt would abort the process.
static int testAbsentRuntime()
{
    const QByteArray saved = qgetenv("QTWEBENGINEPROCESS_PATH");
    QTemporaryDir empty;
    qputenv("QTWEBENGINEPROCESS_PATH", QFile::encodeName(empty.path() + "/QtWebEngineProcess"));
    expect(api->available(nullptr, 0) == 0, "available() answers 0 without the helper process");
    Host h;
    hts_browser_login_request r = request(&h, "absent", "/home");
    int32_t res = 0;
    expect(api->open(&r, &res) == 0 && res == HTS_BL_RESULT_NO_RUNTIME, "open() answers NO_RUNTIME");
    expect(api->run(&r) == HTS_BL_RESULT_NO_RUNTIME, "run() answers NO_RUNTIME");
    expect(api->cookies("absent", HTS_BL_PROFILE_MEMORY, [](void *, const hts_browser_login_cookie *) -> int32_t {
        return 1;
    }, nullptr) == HTS_BL_RESULT_NO_RUNTIME, "cookies() answers NO_RUNTIME");
    expect(h.events.isEmpty(), "a refused call calls nothing back");
    QString helper = QString::fromLocal8Bit(saved);

    for (const QString &dir : {
                QLibraryInfo::path(QLibraryInfo::LibraryExecutablesPath), QLibraryInfo::path(QLibraryInfo::BinariesPath)
            }) {
        for (const char *name : {
                    "/QtWebEngineProcess", "/QtWebEngineProcess.exe"
                }) {
            if (helper.isEmpty() && QFileInfo::exists(dir + name)) {
                helper = dir + name;
            }
        }
    }

    if (helper.isEmpty()) {
        std::printf("SKIP: no helper process to point QTWEBENGINEPROCESS_PATH at\n");
    } else {
        qputenv("QTWEBENGINEPROCESS_PATH", QFile::encodeName(helper));
        expect(api->available(nullptr, 0) == 1, "available() answers 1 when QTWEBENGINEPROCESS_PATH names the helper");
    }

    if (saved.isEmpty()) {
        qunsetenv("QTWEBENGINEPROCESS_PATH");
    } else {
        qputenv("QTWEBENGINEPROCESS_PATH", saved);
    }

    expect(api->available(nullptr, 0) == 1, "available() answers 1 with the helper process");
    std::printf("%d failure(s)\n", failures);
    return exitCode();
}

static void testParentGone()
{
    for (const bool harvesting : {
                false, true
            }) {
        QWidget *parent = new QWidget();
        parent->show();
        Host h;
        h.parent = parent;
        traced.events.clear();
        hts_browser_login_request r = request(&h, "gone", "/login");
        api->open(&r, nullptr);
        expect(waitFor([&]() {
            return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200)) && h.events.contains("open");
        }), "the session logs in");
        // On Qt 6.11+ the second pass sets sid again unchanged, which reports no added cookie.
        waitFor([]() {
            return false;
        }, 1000);

        if (harvesting) {
            button(windowOf(parent), "Done")->click();
        } else {
            expect(waitFor([&]() {
                return windowOf(parent)->findChild<QLineEdit *>()->text().endsWith("/home");
            }), "the login page moves on to /home");
        }

        h.parent = nullptr;
        delete parent;

        if (harvesting) {
            expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON) && h.cookies.contains("sid"),
                   "a parent destroyed during a harvest leaves its result");
            expect(h.info.contains("window-size"), "a harvest keeps the window size it saw");
        } else {
            expect(finishedWith(h, HTS_BL_RESULT_BROWSER_GONE) && h.cookies.isEmpty(),
                   "a parent destroyed during a session ends it as BROWSER_GONE");
            expect(!h.info.contains("window-size"), "BROWSER_GONE reports no window size it lost");
            expect(h.info.value("final-url") == (base + "/home").toUtf8(),
                   qPrintable("BROWSER_GONE reports the last page, not the start, got "
                              + QString::fromUtf8(h.info.value("final-url"))));
        }
    }

    api->forget("gone", HTS_BL_PROFILE_MEMORY, 0);
}

/// The host deletes the parent inside an alert() box, so the window must wait for the box to close.
static void testParentGoneInAlert()
{
    std::fprintf(stderr, "CASE: a parent deleted during an alert\n");
    // A native macOS box runs its own loop, where no test timer runs.
    const bool native = !QCoreApplication::testAttribute(Qt::AA_DontUseNativeDialogs);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QWidget *parent = new QWidget();
    parent->show();
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "alertgone", "/alert");
    api->open(&r, nullptr);
    QPointer<QDialog> w = windowOf(parent);
    QPointer<QMessageBox> held;
    QList<QPointer<QObject>> dropped;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &poll, [&]() {
        const QList<QMessageBox *> boxes = jsDialogs(parent);

        if (boxes.isEmpty()) {
            return;
        }

        // This runs inside the box's loop.
        poll.stop();
        held = boxes.first();
        dropped << w.data() << held.data();

        for (QWebEngineView *v : w->findChildren<QWebEngineView *>()) {
            dropped << v << v->page();
        }

        h.parent = nullptr;
        delete parent;
        // A host that closes the login now still gets BROWSER_GONE.
        api->close(h.id, HTS_BL_CLOSE_DISCARD);
        expect(std::none_of(dropped.begin(), dropped.end(), [](const QPointer<QObject> &o) {
            return o.isNull();
        }), "the window, the view and the box wait for the alert to return");
        expect(!w.isNull() && !w->isVisible(), "a parent deleted during an alert hides the login window");
        // On macOS, the deletes above can use up the wake-up that ends the box's loop.
        QCoreApplication::eventDispatcher()->interrupt();
    });
    QTimer rescue;
    rescue.setSingleShot(true);
    QObject::connect(&rescue, &QTimer::timeout, &rescue, [&]() {
        if (!held.isNull()) {
            held->reject();
        }
    });
    rescue.start(30000);
    poll.start(50);
    expect(waitFor([&]() {
        return !dropped.isEmpty();
    }), "control: the page shows an alert box, before its parent is deleted");
    expect(waitFor([&]() {
        return allGone(dropped);
    }, 10000), "the window of a deleted parent is deleted once the alert returns");
    expect(finishedWith(h, HTS_BL_RESULT_BROWSER_GONE), "a parent deleted during an alert ends the login as BROWSER_GONE");
    rescue.stop();
    api->forget("alertgone", HTS_BL_PROFILE_MEMORY, 0);
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs, !native);
}

/// A FRESH wipe from a crash callback leaves the crashed page alone.
static void testFreshInsideSignal(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/fresh").toUtf8();
    Host a, b;
    a.parent = parent;
    b.parent = parent;
    int32_t freshResult = HTS_BL_RESULT_NONE;
    QPointer<QWebEngineView> aView;
    bool viewKept = false;
    int32_t crashAgain = HTS_BL_RESULT_NONE;
    a.whenInfo = [&](Host * self, const char *key) {
        if (std::strcmp(key, "renderer-crash") == 0 && freshResult == HTS_BL_RESULT_NONE) {
            crashAgain = tapi->crash_renderer(self->id);
            hts_browser_login_request rb = request(&b, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
            api->open(&rb, &freshResult);
            viewKept = !aView.isNull();
        }
    };
    hts_browser_login_request ra = request(&a, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
    traced.events.clear();
    const hts_browser_login_id ia = api->open(&ra, nullptr);
    expect(waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200)) && a.events.contains("open");
    }), "the KEEP session logs in");
    aView = windowOf(parent)->findChild<QWebEngineView *>();
    traced.events.clear();
    expect(tapi->crash_renderer(ia) == HTS_BL_RESULT_OK, "crash_renderer() kills the renderer");
    const QRegularExpression crashed(QString("^%1:").arg(HTS_BL_EV_RENDERER_CRASH));
    expect(waitFor([&]() {
        return !traced.events.filter(crashed).isEmpty();
    }), "renderProcessTerminated arrives");
    expect(waitFor([&]() {
        return b.events.contains("open") && profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).isEmpty();
    }), "open(FRESH) inside the crash signal opens, then wipes the profile");
    expect(freshResult == HTS_BL_RESULT_OK && a.finished == 0, "the crashed session stays open");
    expect(crashAgain == HTS_BL_RESULT_NO_BROWSER, "crash_renderer() leaves a renderer that ended alone");
    expect(viewKept, "open(FRESH) inside the signal leaves the signalling page alone");
    expect(windowOf(parent) != nullptr && windowOf(parent)->findChild<QWebEngineView *>() != nullptr,
           "the window opened during the wipe gets its page");
    api->close(ia, HTS_BL_CLOSE_DISCARD);
    api->close(b.id, HTS_BL_CLOSE_DISCARD);
    expect(waitFor([&]() {
        return a.finished > 0 && b.finished > 0;
    }), "both sessions end");
    api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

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
    Host fresh;
    hts_browser_login_request rf = request(&fresh, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
    int32_t freshResult = HTS_BL_RESULT_NONE;
    Host other;
    // Inside a callback, the close is still queued, and the session still open.
    other.whenOpen = [&](Host *) {
        api->close(id, HTS_BL_CLOSE_HARVEST);
        api->open(&rf, &freshResult);
    };
    hts_browser_login_request ro = request(&other, "other", "/home");
    api->open(&ro, nullptr);
    expect(waitFor([&]() {
        return freshResult != HTS_BL_RESULT_NONE;
    }) && freshResult == HTS_BL_RESULT_BUSY, "open(FRESH) after a queued close(HARVEST) of its profile answers BUSY");
    api->close(other.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST) && h.cookies.contains("keep"), "the harvest keeps its cookies");
    expect(profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).contains("keep") && QDir(folder).exists(),
           "a KEEP profile keeps its login and its folder");

    Host ending;
    ending.parent = parent;
    hts_browser_login_request re = request(&ending, folder.constData(), "/home", HTS_BL_PROFILE_KEEP);
    api->open(&re, nullptr);
    QDialog *we = windowOf(parent);
    waitFor([&]() {
        return ending.events.contains("open");
    });
    button(we, "Done")->click();
    freshResult = HTS_BL_RESULT_NONE;
    expect(api->open(&rf, &freshResult) == 0 && freshResult == HTS_BL_RESULT_BUSY,
           "open(FRESH) during a harvest of its profile answers BUSY");
    expect(finishedWith(ending, HTS_BL_RESULT_DONE_BUTTON) && ending.cookies.contains("keep"),
           "the Done harvest keeps its cookies");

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

/// Loads /storage in W. Returns its title: "empty" for a first visit, "set" after one.
static QString storageMark(QDialog *w)
{
    static int visits = 0;
    const QString prefix = QString::number(++visits) + ":";
    visit(w, "/storage?" + QString::number(visits));
    QString title;
    waitFor([&]() {
        QWebEngineView *v = w->findChild<QWebEngineView *>();
        title = v == nullptr ? QString() : v->title();
        return title.startsWith(prefix);
    });
    return title.mid(prefix.size());
}

static QByteArray echoCookie(QDialog *w)
{
    const int before = echoes;
    visit(w, "/echo-cookie");
    waitFor([&]() {
        return echoes > before;
    });
    return echoedCookie;
}

static bool signedOut(const QByteArray &cookie)
{
    return !cookie.contains("sid=");
}

/// Returns the generation numbers in FOLDER.
static QList<int> gens(const QByteArray &folder)
{
    QList<int> list;

    for (const QString &e : QDir(QString::fromUtf8(folder)).entryList(QStringList() << "gen-*", QDir::Dirs)) {
        list << e.mid(4).toInt();
    }

    return list;
}

static int genErases = 0;

/// Fails the first three deletes of a generation folder, as Windows does while Chromium holds it.
static bool lockGens(const QString &folder)
{
    return !QFileInfo(folder).fileName().startsWith("gen-") || ++genErases > 3;
}

/// Clear retries deleting a locked old generation folder.
static void testClearRetriesLockedGen(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/locked").toUtf8();
    Host a;
    a.parent = parent;
    hts_browser_login_request ra = request(&a, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    QDialog *w = windowOf(parent);
    expect(w != nullptr && waitFor([&]() {
        return w->findChild<QLineEdit *>()->text().endsWith("/home");
    }), "a KEEP session logs in");

    if (w == nullptr) {
        return;
    }

    genErases = 0;
    qtBrowserLoginEraseHook(lockGens);
    button(w, "Clear login")->click();
    expect(waitFor([&]() {
        return gens(folder).size() == 1;
    }), "Clear deletes the old generation folder once it is no longer locked");
    expect(genErases > 3, "control: the first deletes failed");
    qtBrowserLoginEraseHook(nullptr);
    api->close(a.id, HTS_BL_CLOSE_DISCARD);
    expect(waitFor([&]() {
        return a.finished > 0;
    }), "the session ends");
    api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

static void testDiskClear(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/clear").toUtf8();
    Host a;
    a.parent = parent;
    hts_browser_login_request ra = request(&a, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    QDialog *w = windowOf(parent);
    expect(w != nullptr && waitFor([&]() {
        return w->findChild<QLineEdit *>()->text().endsWith("/home");
    }), "a KEEP session logs in");

    if (w == nullptr) {
        return;
    }

    expect(echoCookie(w).contains("sid=secret"), "the browser sends the login cookie");
    expect(storageMark(w) == "empty" && storageMark(w) == "set", "local storage keeps a mark");
    const QList<int> before = gens(folder);
    button(w, "Clear login")->click();
    expect(signedOut(echoCookie(w)), "after Clear, the browser no longer sends the login cookie");
    expect(storageMark(w) == "empty", "Clear wipes the local storage of a disk profile");
    expect(waitFor([&]() {
        return gens(folder).size() == 1;
    }) && before.size() == 1 && gens(folder).first() > before.first(), "Clear moves to a new generation folder");

    visit(w, "/login");
    expect(waitFor([&]() {
        return w->findChild<QLineEdit *>()->text().endsWith("/home");
    }) && storageMark(w) == "set", "the session logs in again, with a mark in the new local storage");
    Host b;
    hts_browser_login_request rb = request(&b, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
    int32_t freshResult = HTS_BL_RESULT_NONE;
    api->open(&rb, &freshResult);
    expect(freshResult == HTS_BL_RESULT_OK && signedOut(echoCookie(w)) && storageMark(w) == "empty",
           "open(FRESH) wipes the cookies and the local storage of an open disk profile");
    api->close(a.id, HTS_BL_CLOSE_DISCARD);
    api->close(b.id, HTS_BL_CLOSE_DISCARD);
    expect(waitFor([&]() {
        return a.finished > 0 && b.finished > 0;
    }), "both sessions end");

    // Each round makes a new browser profile on the same folder.
    int last = gens(folder).value(0, -1);

    for (int round = 0; round < 3; round++) {
        expect(api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK, "forget() answers OK");
        Host c;
        hts_browser_login_request rc = request(&c, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
        api->open(&rc, nullptr);
        expect(waitFor([&]() {
            return profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).contains("keep");
        }), "the folder logs in again after forget()");
        api->close(c.id, HTS_BL_CLOSE_HARVEST);
        expect(finishedWith(c, HTS_BL_RESULT_DONE_HOST), "the session ends");
        const QList<int> now = gens(folder);
        const int newest = now.isEmpty() ? -1 : *std::max_element(now.cbegin(), now.cend());
        expect(newest > last, "a profile made again never reuses a generation");
        last = newest;
    }

    api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

/// A child process runs this, so the parent opens folders an earlier process stored.
static int loginAndQuit(QApplication &app, const QStringList &folders)
{
    for (const QString &f : folders) {
        const QByteArray folder = f.toUtf8();
        Host h;
        hts_browser_login_request r = request(&h, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
        api->open(&r, nullptr);
        expect(waitFor([&]() {
            return profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).contains("keep");
        }), "the child logs in");
        api->close(h.id, HTS_BL_CLOSE_HARVEST);
        expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST), "the child's session ends");
        // Chromium writes cookies to disk late, and an exit before that loses them.
        expect(waitFor([&]() {
            QDirIterator it(f, QStringList() << "Cookies", QDir::Files, QDirIterator::Subdirectories);
            bool stored = false;

            while (it.hasNext()) {
                QFile db(it.next());
                stored = stored || (db.open(QIODevice::ReadOnly) && db.readAll().contains("keep"));
            }

            return stored;
        }, 90000), "the child's cookie reaches the disk");
    }

    QTimer::singleShot(0, &app, []() {
        QCoreApplication::exit(0);
    });
    app.exec();
    return exitCode();
}

static int32_t countCookies(const QByteArray &folder, QList<QByteArray> *names)
{
    return api->cookies(folder.constData(), HTS_BL_PROFILE_KEEP,
    [](void *ctx, const hts_browser_login_cookie * c) -> int32_t {
        static_cast<QList<QByteArray> *>(ctx)->append(c->name);
        return 1;
    }, names);
}

static void testClosedFolder(QWidget *parent)
{
    QTemporaryDir tmp;
    QList<QByteArray> names;
    const QByteArray empty = (tmp.path() + "/empty").toUtf8();
    QDir().mkpath(QString::fromUtf8(empty));
    expect(countCookies(empty, &names) == HTS_BL_RESULT_UNSUPPORTED && names.isEmpty(),
           "cookies() of a KEEP folder no session opened answers UNSUPPORTED");
    expect(countCookies((tmp.path() + "/none").toUtf8(), &names) == HTS_BL_RESULT_OK,
           "cookies() of a KEEP folder that does not exist answers OK");

    const QByteArray stored = (tmp.path() + "/stored").toUtf8();
    QProcess child;
    child.setProcessChannelMode(QProcess::ForwardedChannels);
    child.start(QCoreApplication::applicationFilePath(), QStringList() << "--login-and-quit" << stored);
    expect(child.waitForFinished(180000) && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0,
           "a child process logs in on a KEEP folder");

    Host h;
    h.parent = parent;
    hts_browser_login_request rh = request(&h, stored.constData(), "/home", HTS_BL_PROFILE_KEEP);
    api->open(&rh, nullptr);
    QDialog *w = windowOf(parent);
    // sid is a session cookie, so only keep outlives the child.
    expect(w != nullptr && echoCookie(w).contains("keep=1"), "KEEP carries the login over to a new process");
    expect(countCookies(stored, &names) == HTS_BL_RESULT_UNSUPPORTED && names.isEmpty(),
           "cookies() of a KEEP profile from an earlier run answers UNSUPPORTED, even while it is open");
    api->close(h.id, HTS_BL_CLOSE_HARVEST);
    // A tripwire: this fails once Qt fixes QTBUG-120535, so the known issue can go.
    expect(finishedWith(h, HTS_BL_RESULT_DONE_HOST) && !h.cookies.contains("keep"),
           "known issue: the harvest misses the cookies an earlier run stored");
    api->forget(stored.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

/// Two names of one folder share one profile.
static void testAliasedFolder(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray real = (tmp.path() + "/real").toUtf8();
    const QByteArray alias = (tmp.path() + "/alias").toUtf8();
    QDir().mkpath(QString::fromUtf8(real));

    // Windows makes a shortcut file, which is no folder.
    if (!QFile::link(QString::fromUtf8(real), QString::fromUtf8(alias))
            || !QFileInfo(QString::fromUtf8(alias)).isDir()) {
        std::printf("SKIP: no symbolic link here\n");
        return;
    }

    Host a, b;
    a.parent = parent;
    b.parent = parent;
    traced.events.clear();
    hts_browser_login_request ra = request(&a, real.constData(), "/login", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    expect(waitFor([&]() {
        return profileCookies(real.constData(), HTS_BL_PROFILE_KEEP).contains("sid");
    }), "the real folder logs in");
    hts_browser_login_request rb = request(&b, alias.constData(), "/home", HTS_BL_PROFILE_KEEP);
    api->open(&rb, nullptr);
    expect(traced.events.filter(QString("%1:0:").arg(HTS_BL_EV_PROFILE_CREATED)).size() == 1,
           "a symlink to an open folder opens no second profile");
    expect(profileCookies(alias.constData(), HTS_BL_PROFILE_KEEP).contains("sid"), "the symlink reads the same login");
    api->close(a.id, HTS_BL_CLOSE_DISCARD);
    api->close(b.id, HTS_BL_CLOSE_DISCARD);
    waitFor([&]() {
        return a.finished > 0 && b.finished > 0;
    });
    api->forget(real.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

/// A session discarded inside on_clear keeps the wipe, and Clear and open() still work after it and after forget().
static void testDiscardInClear(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/discard").toUtf8();
    Host a;
    a.parent = parent;
    a.whenClear = [](Host * self) {
        api->close(self->id, HTS_BL_CLOSE_DISCARD);
    };
    traced.events.clear();
    hts_browser_login_request ra = request(&a, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    QDialog *w = windowOf(parent);
    expect(w != nullptr && waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_COOKIE, 0, "sid")) && a.events.contains("open");
    }), "the discard-in-Clear session logs in");

    if (w == nullptr) {
        return;
    }

    button(w, "Clear login")->click();
    expect(finishedWith(a, HTS_BL_RESULT_DISCARDED) && a.clears == 1, "a session discarded inside on_clear ends");
    expect(!profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).contains("sid"),
           "the Clear wipe completes for a session discarded inside on_clear");

    for (int round = 0; round < 2; round++) {
        Host b;
        b.parent = parent;
        hts_browser_login_request rb = request(&b, folder.constData(), "/home", HTS_BL_PROFILE_KEEP);
        int32_t result = HTS_BL_RESULT_NONE;
        api->open(&rb, &result);
        QDialog *wb = windowOf(parent);
        expect(result == HTS_BL_RESULT_OK && wb != nullptr && waitFor([&]() {
            return b.events.contains("open");
        }), "open() after the discarded Clear works");

        if (wb != nullptr) {
            button(wb, "Clear login")->click();
        }

        expect(b.clears == 1, "Clear works again after the discarded Clear");
        api->close(b.id, HTS_BL_CLOSE_HARVEST);
        expect(finishedWith(b, HTS_BL_RESULT_DONE_HOST) && !b.cookies.contains("sid"),
               "the next session sees the wiped profile");
        expect(api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000) == HTS_BL_RESULT_OK,
               "forget() after a Clear answers OK");
    }
}

/// A Done click queued before a posted FRESH wipe harvests first, and the FRESH session harvests after the wipe.
static void testWipeAfterQueuedDone(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/race").toUtf8();
    Host a;
    a.parent = parent;
    traced.events.clear();
    hts_browser_login_request ra = request(&a, folder.constData(), "/login", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    QDialog *w = windowOf(parent);
    expect(w != nullptr && waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_COOKIE, 0, "sid")) && a.events.contains("open");
    }), "the race session logs in");
    Host b, fresh, other, late;
    hts_browser_login_request rb = request(&b, folder.constData(), "/home", HTS_BL_PROFILE_KEEP);
    const hts_browser_login_id bId = api->open(&rb, nullptr);
    hts_browser_login_request rf = request(&fresh, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
    hts_browser_login_request rl = request(&late, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
    int32_t freshResult = HTS_BL_RESULT_NONE;
    int32_t lateResult = HTS_BL_RESULT_NONE;
    bool lateBeforeWipe = false;
    QObject scope; // cancels both timers before the captures go away
    other.whenOpen = [&](Host *) {
        QMetaObject::invokeMethod(button(w, "Done"), &QPushButton::click, Qt::QueuedConnection);
        api->close(api->open(&rf, &freshResult), HTS_BL_CLOSE_HARVEST);
        // B's later harvest delays the wipe, and the FRESH harvest with it.
        QTimer::singleShot(150, &scope, [bId]() {
            api->close(bId, HTS_BL_CLOSE_HARVEST);
        });
    };
    // Both other harvests ended, but the FRESH session still waits for its wipe.
    b.whenFinished = [&](Host *) {
        QTimer::singleShot(50, &scope, [&]() {
            // The FRESH session must still be Open, or an older guard answers BUSY.
            lateBeforeWipe = fresh.finished == 0
                             && profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).contains("sid");
            api->close(api->open(&rl, &lateResult), HTS_BL_CLOSE_DISCARD);
        });
    };
    hts_browser_login_request ro = request(&other, "other", "/home");
    api->open(&ro, nullptr);
    expect(finishedWith(a, HTS_BL_RESULT_DONE_BUTTON) && a.cookies.contains("sid"),
           "a Done click queued before a FRESH wipe keeps its cookies");
    expect(freshResult == HTS_BL_RESULT_OK && waitFor([&]() {
        return profileCookies(folder.constData(), HTS_BL_PROFILE_KEEP).isEmpty();
    }), "the FRESH wipe runs once the harvest ended");
    expect(finishedWith(fresh, HTS_BL_RESULT_DONE_HOST) && !fresh.cookies.contains("sid"),
           "a FRESH session closed before its wipe harvests none of the old cookies");
    expect(finishedWith(b, HTS_BL_RESULT_DONE_HOST) && waitFor([&]() {
        return lateResult != HTS_BL_RESULT_NONE;
    }) && lateResult == HTS_BL_RESULT_BUSY && lateBeforeWipe, "a FRESH open waits for a harvest that waits for a wipe");
    api->close(other.id, HTS_BL_CLOSE_DISCARD);
    waitFor([&]() {
        return other.finished > 0;
    });
    api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

/// A drop and gesture target that counts the events it gets, by type.
class DropCounter : public QWidget
{
    public:
        explicit DropCounter(QWidget *parent) : QWidget(parent)
        {
            setAcceptDrops(true);
            grabGesture(Qt::TapGesture);
        }

        QMap<QEvent::Type, int> seen;

    protected:
        bool event(QEvent *e) override
        {
            seen[e->type()]++;
            return QWidget::event(e);
        }

        void dragEnterEvent(QDragEnterEvent *e) override
        {
            e->acceptProposedAction();
        }

        void dragMoveEvent(QDragMoveEvent *e) override
        {
            e->acceptProposedAction();
        }

        void dropEvent(QDropEvent *e) override
        {
            e->acceptProposedAction();
        }
};

/// Sends a drag enter or move to W. Qt 6.4 takes a QPoint, which newer Qt deprecates for a QPointF.
template <typename Drag> static void drag(QObject *w, const QPointF &at, const QMimeData *data)
{
    if constexpr (std::is_constructible_v<Drag, QPointF, Qt::DropActions, const QMimeData *, Qt::MouseButtons,
                  Qt::KeyboardModifiers>) {
        Drag e(at, Qt::CopyAction, data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(w, &e);
    } else {
        Drag e(at.toPoint(), Qt::CopyAction, data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(w, &e);
    }
}

/// The paths a drag takes to TARGET: through its native window, then straight to it.
static QList<QPair<QObject *, QPointF>> dragPaths(DropCounter *target)
{
    return QList<QPair<QObject *, QPointF>>() << qMakePair(target->window()->windowHandle(),
            target->mapTo(target->window(), QPointF(5, 5))) << qMakePair(static_cast<QObject *>(target), QPointF(5, 5));
}

/// Starts dragging DATA over TARGET.
static void enterOn(DropCounter *target, const QMimeData *data)
{
    for (const QPair<QObject *, QPointF> &p : dragPaths(target)) {
        drag<QDragEnterEvent>(p.first, p.second, data);
    }
}

/// Moves a drag of DATA over TARGET, then drops it. Qt sends both only to the widget that took the drag enter.
/// Returns how many of the enter, move and drop events TARGET got since BEFORE.
static int moveAndDropOn(DropCounter *target, const QMimeData *data, const QMap<QEvent::Type, int> before)
{
    for (const QPair<QObject *, QPointF> &p : dragPaths(target)) {
        drag<QDragMoveEvent>(p.first, p.second, data);
        QDropEvent drop(p.second, Qt::CopyAction, data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(p.first, &drop);
    }

    int got = 0;

    for (const QEvent::Type type : {
                QEvent::DragEnter, QEvent::DragMove, QEvent::Drop
            }) {
        got += target->seen.value(type) > before.value(type) ? 1 : 0;
    }

    return got;
}

/// Drags a URL over TARGET and drops it. Returns how many of the enter, move and drop events it got.
static int dropOn(DropCounter *target)
{
    QMimeData data;
    data.setUrls(QList<QUrl>() << QUrl("http://example.com/"));
    const QMap<QEvent::Type, int> before = target->seen;
    enterOn(target, &data);
    return moveAndDropOn(target, &data, before);
}

/// Sends a native gesture and a tap gesture to TARGET. Returns how many of the two it got.
static int gestureOn(DropCounter *target)
{
    const QMap<QEvent::Type, int> before = target->seen;
    const QPointF at(5, 5);
    QNativeGestureEvent zoom(Qt::ZoomNativeGesture, QPointingDevice::primaryPointingDevice(), 2, at, at,
                             target->mapToGlobal(at), 0.5, QPointF());
    QApplication::sendEvent(target, &zoom);
    QTapGesture tap;
    QGestureEvent gesture(QList<QGesture *>() << &tap);
    QApplication::sendEvent(target, &gesture);
    return (target->seen.value(QEvent::NativeGesture) > before.value(QEvent::NativeGesture) ? 1 : 0)
           + (target->seen.value(QEvent::Gesture) > before.value(QEvent::Gesture) ? 1 : 0);
}

/// Commits "x" to EDIT, as an input method does. Returns whether its text changed.
static bool commitTo(QLineEdit *edit)
{
    const QString before = edit->text();
    QInputMethodEvent e;
    e.setCommitString("x");
    QApplication::sendEvent(edit, &e);
    return edit->text() != before;
}

/// An input method commit, a drag and a gesture never reach the parent during a login.
static void testImeAndDrop()
{
    QWidget top;
    QLineEdit *edit = new QLineEdit(&top);
    edit->setGeometry(0, 0, 100, 30);
    DropCounter *target = new DropCounter(&top);
    target->setGeometry(0, 40, 100, 50);
    top.resize(200, 100);
    top.show();
    edit->setFocus();
    expect(commitTo(edit), "an input method commit reaches the parent before the login");
    expect(dropOn(target) == 3, "a drag and a drop reach the parent before the login");
    expect(gestureOn(target) == 2, "a native gesture and a gesture reach the parent before the login");
    // A drag the parent took before the login, so Qt would send it the move and the drop.
    QMimeData pending;
    pending.setUrls(QList<QUrl>() << QUrl("http://example.com/"));
    enterOn(target, &pending);

    Host h;
    h.parent = &top;
    hts_browser_login_request r = request(&h, "ime", "/home");
    api->open(&r, nullptr);
    waitFor([&]() {
        return h.events.contains("open");
    });
    // Qt drops these at a blocked window before any widget sees them, so only the filter can be checked here.
    if (blockByFilter) {
        expect(!commitTo(edit), "an input method commit does not reach the parent during the login");
        expect(moveAndDropOn(target, &pending, target->seen) == 0,
               "a drag begun before the login neither moves nor drops on the parent during it");
        expect(dropOn(target) == 0, "no drag nor drop reaches the parent during the login");
        expect(gestureOn(target) == 0, "no gesture reaches the parent during the login");
    }

    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "the input method session ends");
    api->forget("ime", HTS_BL_PROFILE_MEMORY, 0);
}

/// The user cannot close the parent during a login, but the host still can.
static void testParentClose()
{
    QWidget top;
    top.resize(200, 100);
    top.show();
    Host h;
    h.parent = &top;
    hts_browser_login_request r = request(&h, "close", "/home");
    api->open(&r, nullptr);
    waitFor([&]() {
        return h.events.contains("open");
    });

    // Qt drops a blocked window's close before the window sees it, so only the filter can be checked here.
    if (blockByFilter) {
        // A close sent to the native window is what the title bar button sends.
        QCloseEvent userClose;
        QApplication::sendEvent(top.windowHandle(), &userClose);
        expect(top.isVisible() && windowOf(&top) != nullptr, "the user cannot close the parent during the login");
    }

    expect(top.close() && !top.isVisible(), "the host can close the parent during the login");
    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(waitFor([&]() {
        return h.finished > 0;
    }), "the session on a closed parent ends");
    api->forget("close", HTS_BL_PROFILE_MEMORY, 0);
}

/// Menus open on the parent at open() close, so the login window takes the keys.
static void testPopupsBeforeOpen()
{
    QWidget top;
    top.resize(200, 100);
    top.show();
    QMenu loose;
    loose.addAction("loose");
    QMenu *owned = new QMenu(&top);
    owned->addAction("owned");
    loose.popup(top.mapToGlobal(QPoint(10, 10)));
    owned->popup(top.mapToGlobal(QPoint(20, 20)));
    expect(loose.isVisible() && owned->isVisible(), "both menus open before the login");
    Host h;
    h.parent = &top;
    hts_browser_login_request r = request(&h, "popups", "/home");
    api->open(&r, nullptr);
    waitFor([&]() {
        return h.events.contains("open");
    });
    expect(!loose.isVisible() && !owned->isVisible() && QApplication::activePopupWidget() == nullptr,
           "opening a login closes the menus");
    QDialog *w = windowOf(&top);
    QLineEdit *address = w == nullptr ? nullptr : w->findChild<QLineEdit *>();

    if (address != nullptr) {
        address->setFocus();
        const QString before = address->text();
        QKeyEvent key(QEvent::KeyPress, Qt::Key_Z, Qt::NoModifier, "z");
        QApplication::sendEvent(w->windowHandle(), &key);
        expect(address->text() == before + "z", "the login window takes a key after the menus close");
    } else {
        expect(false, "the login window has an address field");
    }

    api->close(h.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "the popup session ends");
    api->forget("popups", HTS_BL_PROFILE_MEMORY, 0);
}

/// A menu that deletes the parent as it hides makes open() refuse that parent.
static void testPopupDeletesParent()
{
    QPointer<QWidget> top = new QWidget;
    top->resize(200, 100);
    top->show();
    QMenu menu;
    menu.addAction("menu");
    QObject::connect(&menu, &QMenu::aboutToHide, &menu, [&top]() {
        delete top.data();
    });
    menu.popup(top->mapToGlobal(QPoint(10, 10)));
    Host h;
    h.parent = top;
    hts_browser_login_request r = request(&h, "popupparent", "/home");
    int32_t res = HTS_BL_RESULT_NONE;
    expect(api->open(&r, &res) == 0 && res == HTS_BL_RESULT_BAD_REQUEST && top.isNull(),
           "open() refuses a parent a closing menu deleted");
    QCoreApplication::processEvents();
    expect(h.finished == 0 && h.events.isEmpty(), "the refused open starts no session");
    api->forget("popupparent", HTS_BL_PROFILE_MEMORY, 0);
}

/// A menu that runs HANDLER on each close and ignores the close while KEEP is set.
class StubbornMenu : public QMenu
{
    public:
        using QMenu::QMenu;
        bool keep = true;
        std::function<void()> handler;

    protected:
        void closeEvent(QCloseEvent *e) override
        {
            if (handler) {
                handler();
            }

            if (keep) {
                e->ignore();
            } else {
                QMenu::closeEvent(e);
            }
        }
};

/// A menu that ignores its first close and deletes the parent on its second makes open() answer BUSY.
static void testPopupIgnoresClose()
{
    QPointer<QWidget> top = new QWidget;
    top->resize(200, 100);
    top->show();
    StubbornMenu menu;
    menu.addAction("menu");
    int closes = 0;
    menu.handler = [&]() {
        if (++closes == 2) {
            delete top.data();
        }
    };
    menu.popup(top->mapToGlobal(QPoint(10, 10)));
    Host h;
    h.parent = top;
    hts_browser_login_request r = request(&h, "popupkeep", "/home");
    int32_t res = HTS_BL_RESULT_NONE;
    expect(api->open(&r, &res) == 0 && res == HTS_BL_RESULT_BUSY && closes == 1 && !top.isNull(),
           "open() answers BUSY while a popup refuses to close");
    QCoreApplication::processEvents();
    expect(h.finished == 0 && h.events.isEmpty(), "the BUSY open starts no session");
    menu.keep = false;
    menu.close();
    expect(top.isNull() && QApplication::activePopupWidget() == nullptr, "the menu closes on request afterwards");
    api->forget("popupkeep", HTS_BL_PROFILE_MEMORY, 0);
}

/// A menu that opens a new menu as it closes makes open() return BUSY rather than loop.
static void testPopupChain()
{
    QWidget top;
    top.resize(200, 100);
    top.show();
    bool chain = true;
    int opened = 0;
    std::function<void()> openOne = [&]() {
        StubbornMenu *m = new StubbornMenu(&top);
        m->keep = false;
        m->addAction("chain");
        m->handler = [&]() {
            if (chain) {
                openOne();
            }
        };
        opened++;
        m->popup(top.mapToGlobal(QPoint(10, 10)));
    };
    openOne();
    Host h;
    h.parent = &top;
    hts_browser_login_request r = request(&h, "popupchain", "/home");
    int32_t res = HTS_BL_RESULT_NONE;
    expect(api->open(&r, &res) == 0 && res == HTS_BL_RESULT_BUSY && opened > 1,
           "open() answers BUSY when each closed menu opens another");
    chain = false;

    while (QWidget *popup = QApplication::activePopupWidget()) {
        popup->close();
    }

    QCoreApplication::processEvents();
    expect(h.finished == 0 && h.events.isEmpty(), "the chained BUSY open starts no session");
    api->forget("popupchain", HTS_BL_PROFILE_MEMORY, 0);
}

/// Clicks B through its own native window. Returns whether it was clicked.
static bool clickThroughWindow(QPushButton *b)
{
    int clicks = 0;
    const QMetaObject::Connection c = QObject::connect(b, &QPushButton::clicked, b, [&clicks]() {
        clicks++;
    });
    const QPointF at = b->mapTo(b->window(), QPointF(5, 5));

    for (const QEvent::Type type : {
                QEvent::MouseButtonPress, QEvent::MouseButtonRelease
            }) {
        QMouseEvent e(type, at, at, b->window()->mapToGlobal(at), Qt::LeftButton,
                      type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(b->window()->windowHandle(), &e);
    }

    QObject::disconnect(c);
    return clicks > 0;
}

/// Returns the button of a new window of PARENT with window FLAGS.
static QPushButton *windowButton(QWidget *parent, Qt::WindowFlags flags)
{
    QWidget *w = new QWidget(parent, flags);
    w->resize(100, 40);
    QPushButton *b = new QPushButton("window", w);
    b->setGeometry(0, 0, 100, 30);
    w->show();
    return b;
}

/// Does a close from the title bar leave W open?
static bool userCloseKept(QWidget *w)
{
    QCloseEvent userClose;
    QApplication::sendEvent(w->windowHandle(), &userClose);
    return w->isVisible();
}

/// The parent's floating dock, tool windows and other windows are blocked with it until on_finished. A host dialog
/// opened during the login stays usable.
static void testToolWindows()
{
    QMainWindow main;
    main.resize(200, 100);
    main.show();
    QDockWidget *dock = new QDockWidget("dock", &main);
    QPushButton *inDock = new QPushButton("dock", dock);
    dock->setWidget(inDock);
    main.addDockWidget(Qt::LeftDockWidgetArea, dock);
    dock->setFloating(true);
    dock->show();
    QPushButton *inTool = windowButton(&main, Qt::Tool);
    QPushButton *looseTool = windowButton(nullptr, Qt::Tool);
    QDialog *dialog = new QDialog(&main);
    QPushButton *inDialog = new QPushButton("dialog", dialog);
    inDialog->setGeometry(0, 0, 100, 30);
    dialog->show();
    QMainWindow *second = new QMainWindow(&main);
    QPushButton *inSecond = new QPushButton("second", second);
    second->setCentralWidget(inSecond);
    second->resize(100, 40);
    second->show();
    const QList<QPair<QPushButton *, const char *>> otherWindows = {
        {inDialog, "a QDialog of the parent takes no click from the login to on_finished"},
        {inSecond, "a second QMainWindow takes no click from the login to on_finished"},
        {windowButton(&main, Qt::Dialog), "a Qt::Dialog widget takes no click from the login to on_finished"},
        {windowButton(&main, Qt::Window), "a Qt::Window widget takes no click from the login to on_finished"},
    };
    bool before = dock->isWindow() && clickThroughWindow(inDock) && clickThroughWindow(inTool)
                  && clickThroughWindow(looseTool);

    for (const auto &u : otherWindows) {
        before = before && clickThroughWindow(u.first);
    }

    expect(before, "the parent's windows take clicks before the login");
    Host h;
    h.parent = &main;
    hts_browser_login_request r = request(&h, "tools", "/home");
    api->open(&r, nullptr);
    waitFor([&]() {
        return h.events.contains("open");
    });
    expect(!clickThroughWindow(inDock), "the floating dock takes no click during the login");
    expect(!clickThroughWindow(inTool), "the tool window takes no click during the login");
    expect(clickThroughWindow(looseTool), "a tool window of no parent takes a click during the login");

    for (const auto &u : otherWindows) {
        expect(!clickThroughWindow(u.first), u.second);
    }

    // Qt drops a blocked window's close before the window sees it, so only the filter can be checked here.
    if (blockByFilter) {
        expect(userCloseKept(dock) && userCloseKept(inTool->window()),
               "the user cannot close the dock or the tool window");
    }

    expect(inTool->window()->close(), "the host can close the tool window during the login");
    QDialog *host = new QDialog(&main);
    QPushButton *inHost = new QPushButton("host", host);
    inHost->setGeometry(0, 0, 100, 30);
    host->setWindowModality(Qt::ApplicationModal);
    host->show();
    expect(clickThroughWindow(inHost), "an application-modal host dialog opened during the login takes a click");
    QDialog *w = windowOf(&main);
    button(w, "Done")->click();
    expect(!w->isVisible() && clickThroughWindow(inHost) && h.finished == 0,
           "a host dialog opened during the login takes a click between Done and on_finished");
    delete host;
    expect(!clickThroughWindow(inDock) && h.finished == 0,
           "the floating dock takes no click between Done and on_finished");

    for (const auto &u : otherWindows) {
        expect(!clickThroughWindow(u.first) && h.finished == 0, u.second);
    }

    expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON), "the tool window session ends");
    bool after = clickThroughWindow(inDock);

    for (const auto &u : otherWindows) {
        after = after && clickThroughWindow(u.first);
    }

    expect(after, "the parent's windows take clicks again at the end");
    delete looseTool->window();
    api->forget("tools", HTS_BL_PROFILE_MEMORY, 0);
}

/// Window modality blocks the parent's own parent, so it stays blocked until on_finished.
static void testGrandparent()
{
    QWidget grand;
    grand.resize(200, 100);
    QPushButton *inGrand = new QPushButton("grand", &grand);
    inGrand->setGeometry(0, 0, 100, 30);
    grand.show();
    QDialog *parent = new QDialog(&grand);
    parent->resize(200, 100);
    parent->show();
    expect(clickThroughWindow(inGrand), "the parent's parent takes a click before the login");
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "grand", "/home");
    api->open(&r, nullptr);
    expect(waitFor([&]() {
        return h.events.contains("open");
    }), "the grandparent login opens");
    expect(!clickThroughWindow(inGrand), "the parent's parent takes no click during the login");
    QDialog *w = windowOf(parent);
    button(w, "Done")->click();
    expect(!w->isVisible() && !clickThroughWindow(inGrand) && h.finished == 0,
           "the parent's parent takes no click between Done and on_finished");
    expect(finishedWith(h, HTS_BL_RESULT_DONE_BUTTON), "the grandparent login ends");
    expect(clickThroughWindow(inGrand), "the parent's parent takes a click again at the end");
    api->forget("grand", HTS_BL_PROFILE_MEMORY, 0);
}

/// Qt stacks window-modal windows, so the newest login blocks an older login and an older modal dialog of its parent.
static void testModalStacking()
{
    QWidget main;
    main.resize(200, 100);
    main.show();
    QDialog *dialog = new QDialog(&main);
    QPushButton *inDialog = new QPushButton("dialog", dialog);
    inDialog->setGeometry(0, 0, 100, 30);
    dialog->setWindowModality(Qt::ApplicationModal);
    dialog->show();
    expect(clickThroughWindow(inDialog), "the host dialog takes a click before the login");
    Host a, b;
    a.parent = &main;
    b.parent = &main;
    hts_browser_login_request ra = request(&a, "stack", "/home");
    api->open(&ra, nullptr);
    expect(waitFor([&]() {
        return a.events.contains("open");
    }), "the first stacked login opens");
    QPointer<QDialog> first = windowOf(&main);
    expect(!clickThroughWindow(inDialog), "an application-modal host dialog opened before the login takes no click");
    hts_browser_login_request rb = request(&b, "stack", "/home");
    api->open(&rb, nullptr);
    expect(waitFor([&]() {
        return b.events.contains("open");
    }), "the second stacked login opens");
    expect(!first.isNull() && windowOf(&main) != first && !clickThroughWindow(button(first, "Done")) && a.finished == 0,
           "a second login on the same parent blocks the first");
    QDialog *second = windowOf(&main);
    button(second, "Done")->click();
    expect(!second->isVisible() && !clickThroughWindow(button(first, "Done")) && !clickThroughWindow(inDialog)
           && b.finished == 0, "the first login and the host dialog take no click between Done and on_finished");
    expect(finishedWith(b, HTS_BL_RESULT_DONE_BUTTON), "the second stacked login ends with Done");
    expect(!first.isNull() && clickThroughWindow(button(first, "Done")), "the first login takes a click again");
    expect(finishedWith(a, HTS_BL_RESULT_DONE_BUTTON), "the first stacked login ends with Done");
    expect(clickThroughWindow(inDialog), "the host dialog takes a click again at the end");

    // The older login ends while a newer one is open.
    Host c, d;
    c.parent = &main;
    d.parent = &main;
    hts_browser_login_request rc = request(&c, "stack", "/home");
    api->open(&rc, nullptr);
    expect(waitFor([&]() {
        return c.events.contains("open");
    }), "the older login opens");
    QDialog *older = windowOf(&main);
    hts_browser_login_request rd = request(&d, "stack", "/home");
    api->open(&rd, nullptr);
    expect(waitFor([&]() {
        return d.events.contains("open");
    }), "the newer login opens");
    QDialog *newer = windowOf(&main);
    button(older, "Done")->click();
    expect(clickThroughWindow(button(newer, "Go")) && c.finished == 0,
           "the newer login takes a click while the older one ends");
    expect(finishedWith(c, HTS_BL_RESULT_DONE_BUTTON), "the older login ends with Done");
    expect(clickThroughWindow(button(newer, "Done")) && finishedWith(d, HTS_BL_RESULT_DONE_BUTTON),
           "the newer login ends with Done");
    api->forget("stack", HTS_BL_PROFILE_MEMORY, 0);
}

/// A wipe rebuilds an older login's page and must not put it above a newer login of the same parent.
static void testWipeKeepsStacking()
{
    QWidget main, other;
    main.resize(200, 100);
    main.show();
    other.resize(200, 100);
    other.show();
    Host a, b, c;
    a.parent = &main;
    b.parent = &main;
    c.parent = &other;
    hts_browser_login_request ra = request(&a, "stackX", "/home");
    api->open(&ra, nullptr);
    hts_browser_login_request rb = request(&b, "stackY", "/home");
    api->open(&rb, nullptr);
    hts_browser_login_request rc = request(&c, "stackX", "/home");
    api->open(&rc, nullptr);
    expect(waitFor([&]() {
        return a.events.contains("open") && b.events.contains("open") && c.events.contains("open");
    }), "the three logins open");
    const QList<QDialog *> onMain = main.findChildren<QDialog *>("BrowserLoginWindow");
    QDialog *wa = onMain.value(0);
    QDialog *wb = onMain.value(1);
    expect(onMain.size() == 2 && clickThroughWindow(button(wb, "Go")) && !clickThroughWindow(button(wa, "Go")),
           "the newer login on main blocks the older one");
    const QPointer<QWebEngineView> oldView = wa->findChild<QWebEngineView *>();
    button(windowOf(&other), "Clear login")->click();
    expect(waitFor([&]() {
        return oldView.isNull() && wa->findChild<QWebEngineView *>() != nullptr;
    }), "the wipe rebuilds the older login's page");
    expect(clickThroughWindow(button(wb, "Go")) && !clickThroughWindow(button(wa, "Go")),
           "the newer login still takes clicks after the wipe, and the older one still takes none");

    for (Host *h : {
                &a, &b, &c
            }) {
        api->close(h->id, HTS_BL_CLOSE_DISCARD);
    }

    expect(waitFor([&]() {
        return a.finished > 0 && b.finished > 0 && c.finished > 0;
    }), "the stacking sessions end");
    api->forget("stackX", HTS_BL_PROFILE_MEMORY, 0);
    api->forget("stackY", HTS_BL_PROFILE_MEMORY, 0);
}

/// A page built after a posted FRESH wipe keeps the parent's native window, so the parent stays blocked.
static void testParentAfterWipe(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/parentwipe").toUtf8();
    QWidget other;
    other.resize(100, 50);
    other.show();
    Host a, b;
    a.parent = &other;
    b.parent = parent;
    QWindow *handle = parent->windowHandle();
    const WId native = handle->winId();
    bool builtLater = false;
    // Host a keeps the folder open, so b's FRESH wipe must wait.
    hts_browser_login_request rb = request(&b, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
    // Inside a callback, so the FRESH wipe is posted and the page is built after show().
    a.whenOpen = [&](Host *) {
        api->open(&rb, nullptr);
        builtLater = windowOf(parent) != nullptr && windowOf(parent)->isVisible()
                     && windowOf(parent)->findChild<QWebEngineView *>() == nullptr;
    };
    hts_browser_login_request ra = request(&a, folder.constData(), "/home", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    QDialog *w = nullptr;
    expect(waitFor([&]() {
        w = windowOf(parent);
        return w != nullptr && w->findChild<QWebEngineView *>() != nullptr;
    }), "the window gets its page after the wipe");
    expect(builtLater, "the FRESH window is shown before its page");
    expect(parent->windowHandle() == handle && handle->winId() == native,
           "the deferred page keeps the parent's native window");
    expect(w != nullptr && w->windowHandle() != nullptr && w->windowHandle()->transientParent() == parent->windowHandle(),
           "the window stays transient for the parent after the deferred page");
    expect(clickParent(parent) == 0, "the parent takes no click after a FRESH-wipe open");
    api->close(a.id, HTS_BL_CLOSE_DISCARD);
    api->close(b.id, HTS_BL_CLOSE_DISCARD);
    expect(waitFor([&]() {
        return a.finished > 0 && b.finished > 0;
    }), "both parent-wipe sessions end");
    api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

/// The host deletes the parent inside on_info("renderer-crash"), which must not run inside the page's signal.
static void testInfoDeletesParent()
{
    QWidget *parent = new QWidget();
    parent->show();
    Host h;
    h.parent = parent;
    h.whenInfo = [](Host * self, const char *key) {
        if (std::strcmp(key, "renderer-crash") == 0 && self->parent != nullptr) {
            delete self->parent;
            self->parent = nullptr;
        }
    };
    traced.events.clear();
    hts_browser_login_request r = request(&h, "infogone", "/login");
    const hts_browser_login_id id = api->open(&r, nullptr);
    expect(waitFor([&]() {
        return traced.events.contains(traceOf(HTS_BL_EV_NAV_DONE, 200)) && h.events.contains("open");
    }), "the crash session logs in");
    expect(tapi->crash_renderer(id) == HTS_BL_RESULT_OK, "crash_renderer() kills the renderer");
    expect(finishedWith(h, HTS_BL_RESULT_BROWSER_GONE) && h.parent == nullptr,
           "a parent deleted in on_info ends the session as BROWSER_GONE");
    api->forget("infogone", HTS_BL_PROFILE_MEMORY, 0);
}

/// The parent's shortcuts and menu bar do nothing while a login window is open on it, yet show enabled.
static void testShortcuts()
{
    QMainWindow main;
    // The native macOS menu bar sends no event to block, so the test uses Qt's.
    main.menuBar()->setNativeMenuBar(false);
    QMenu *file = main.menuBar()->addMenu("File");
    QAction *menuAction = file->addAction("Save");
    menuAction->setShortcut(QKeySequence("Ctrl+K"));
    QAction *appAction = new QAction("Quit", &main);
    appAction->setShortcut(QKeySequence("Ctrl+J"));
    appAction->setShortcutContext(Qt::ApplicationShortcut);
    main.addAction(appAction);
    int fired = 0;
    QObject::connect(menuAction, &QAction::triggered, menuAction, [&fired]() {
        fired++;
    });
    QObject::connect(appAction, &QAction::triggered, appAction, [&fired]() {
        fired++;
    });
    main.resize(200, 100);
    main.show();
    const auto press = [&main](Qt::Key k) {
        QKeyEvent e(QEvent::KeyPress, k, Qt::ControlModifier);
        QApplication::sendEvent(&main, &e);
    };
    const auto activate = [&main]() {
        main.activateWindow();
        return waitFor([&main]() {
            return QApplication::activeWindow() == &main;
        }, 5000);
    };
    // Clicks File through the main window. Returns whether its menu opened.
    const auto openFile = [&main, file]() {
        const QPoint at = main.menuBar()->mapTo(&main, main.menuBar()->actionGeometry(file->menuAction()).center());
        QMouseEvent e(QEvent::MouseButtonPress, at, main.mapToGlobal(at), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
        QApplication::sendEvent(main.windowHandle(), &e);
        const bool opened = file->isVisible();
        file->hide();
        return opened;
    };
    // Qt fires no shortcut without an active window, not even an application one, and a macOS CI runner may refuse it.
    const bool active = activate();

    if (!active) {
        std::fprintf(stderr, "SKIP: no active window here, so the shortcut checks do not run\n");
    }

    const auto pressAll = [&press]() {
        press(Qt::Key_K);
        press(Qt::Key_J);
    };

    if (active) {
        pressAll();
        expect(fired == 2, "the parent's shortcuts work before the login");
    }

    expect(openFile(), "a click opens the parent's menu before the login");

    Host a, b;
    a.parent = &main;
    b.parent = &main;
    hts_browser_login_request ra = request(&a, "keys", "/home");
    api->open(&ra, nullptr);
    hts_browser_login_request rb = request(&b, "keys", "/home");
    api->open(&rb, nullptr);
    waitFor([&]() {
        return a.events.contains("open") && b.events.contains("open");
    });
    fired = 0;

    if (active) {
        // An application shortcut fires whatever window is active, so try it with the login window active too.
        press(Qt::Key_J);
        expect(activate(), "the parent can still be activated");
        pressAll();
        expect(fired == 0, "the parent's shortcuts do nothing during the login");
    }

    expect(main.menuBar()->isEnabled(), "the parent's menu bar shows enabled during the login");
    expect(!openFile(), "a click opens no parent menu during the login");
    api->close(a.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(a, HTS_BL_RESULT_DISCARDED), "the first login ends");
    expect(!openFile(), "the menu stays shut while another login window is open");
    api->close(b.id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(b, HTS_BL_RESULT_DISCARDED), "the second login ends");
    expect(openFile(), "a click opens the parent's menu again at the end");

    if (active) {
        expect(activate(), "the main window is active again");
        pressAll();
        expect(fired == 2, "the parent's shortcuts work again at the end");
    }

    api->forget("keys", HTS_BL_PROFILE_MEMORY, 0);
}

static void testForeignParent()
{
    QWindow native;
    native.create();
    Host h;
    hts_browser_login_request r = request(&h, "foreign", "/home");
    r.parent = reinterpret_cast<void *>(native.winId());
    const hts_browser_login_id id = api->open(&r, nullptr);
    QDialog *w = nullptr;

    for (QWidget *top : QApplication::topLevelWidgets()) {
        if (top->objectName() == "BrowserLoginWindow" && top->isVisible()) {
            w = static_cast<QDialog *>(top);
        }
    }

    // The offscreen platform has no foreign windows, so there the window opens with no parent.
    const bool foreign = QGuiApplication::platformName() != "offscreen";
    expect(w != nullptr && w->windowHandle() != nullptr && (w->windowHandle()->transientParent() != nullptr) == foreign
           && w->windowModality() == Qt::NonModal, "a foreign parent gets a transient window");
    api->close(id, HTS_BL_CLOSE_DISCARD);
    expect(finishedWith(h, HTS_BL_RESULT_DISCARDED), "the foreign-parent session ends");
    api->forget("foreign", HTS_BL_PROFILE_MEMORY, 0);
}

/// A window whose page waits for a wipe keeps its foreign transient parent.
static void testForeignParentAfterWipe(QWidget *parent)
{
    QTemporaryDir tmp;
    const QByteArray folder = (tmp.path() + "/foreign").toUtf8();
    QWindow native;
    native.create();
    Host a, b;
    a.parent = parent;
    hts_browser_login_request rb = request(&b, folder.constData(), "/home", HTS_BL_PROFILE_FRESH);
    rb.parent = reinterpret_cast<void *>(native.winId());
    // Inside a callback, so the FRESH wipe is posted and the page is built after show().
    a.whenOpen = [&rb](Host *) {
        api->open(&rb, nullptr);
    };
    hts_browser_login_request ra = request(&a, folder.constData(), "/home", HTS_BL_PROFILE_KEEP);
    api->open(&ra, nullptr);
    QDialog *w = nullptr;
    expect(waitFor([&]() {
        for (QWidget *top : QApplication::topLevelWidgets()) {
            if (top->objectName() == "BrowserLoginWindow" && top->parentWidget() == nullptr) {
                w = static_cast<QDialog *>(top);
            }
        }

        return w != nullptr && w->findChild<QWebEngineView *>() != nullptr;
    }), "the foreign-parent window gets its page after the wipe");
    const bool foreign = QGuiApplication::platformName() != "offscreen";
    const QWindow *transient = w == nullptr || w->windowHandle() == nullptr ? nullptr
                               : w->windowHandle()->transientParent();
    expect(w != nullptr && (transient != nullptr && transient->winId() == native.winId()) == foreign,
           "a page built after the wipe keeps the foreign transient parent");
    api->close(a.id, HTS_BL_CLOSE_DISCARD);
    api->close(b.id, HTS_BL_CLOSE_DISCARD);
    expect(waitFor([&]() {
        return a.finished > 0 && b.finished > 0;
    }), "both foreign-wipe sessions end");
    api->forget(folder.constData(), HTS_BL_PROFILE_KEEP, 5000);
}

/// Exits the application with one aboutToQuit, which older Qt emits only when exec() returns.
static void quitApp()
{
    bool emitted = false;
    const QMetaObject::Connection c = QObject::connect(qApp, &QCoreApplication::aboutToQuit, qApp, [&emitted]() {
        emitted = true;
    });
    QCoreApplication::exit(0);

    if (!emitted) {
        expect(QMetaObject::invokeMethod(qApp, "aboutToQuit", Qt::DirectConnection) && emitted, "aboutToQuit is sent");
    }

    QObject::disconnect(c);
}

/// QCoreApplication stays exiting until exec().
static void testRunAppExit(QWidget *parent)
{
    Host other;
    other.parent = parent;
    hts_browser_login_request ro = request(&other, "bystander", "/home");
    api->open(&ro, nullptr);
    waitFor([&]() {
        return other.events.contains("open");
    });
    Host h;
    h.parent = parent;
    // Inside a callback, so the quit teardown waits for it to return.
    h.whenOpen = [](Host * self) {
        self->insideOpen = true;
        quitApp();
        self->insideOpen = false;
    };
    bool finishedInsideOpen = false;
    h.whenFinished = [&finishedInsideOpen](Host * self) {
        finishedInsideOpen = self->insideOpen;
    };
    hts_browser_login_request r = request(&h, "exit", "/home");
    const int32_t result = api->run(&r);
    expect(result == HTS_BL_RESULT_DISCARDED && h.finished == 1, "run() ends its session once the application exits");
    expect(!finishedInsideOpen, "the quit teardown leaves a session alone inside its callback");
    expect(other.finished == 1 && other.result == HTS_BL_RESULT_DISCARDED,
           "a quit inside a callback discards the other sessions once it returns");
    expect(traced.events.contains(traceOf(HTS_BL_EV_PROFILE_DESTROYED, 0, "bystander")),
           "a quit inside a callback deletes the profiles once it returns");
}

/// The host's callback exits exec(), which Qt 6.11+ ends with no aboutToQuit of its own.
static void testQuitInCallback(QApplication &app, QWidget *parent)
{
    Host other;
    other.parent = parent;
    hts_browser_login_request ro = request(&other, "bystander", "/home");
    api->open(&ro, nullptr);
    Host h;
    h.parent = parent;
    h.whenOpen = [](Host *) {
        QCoreApplication::exit(0);
    };
    hts_browser_login_request r = request(&h, "quitter", "/home");
    api->open(&r, nullptr);
    app.exec();
    expect(h.finished == 1 && h.result == HTS_BL_RESULT_DISCARDED && other.finished == 1
           && other.result == HTS_BL_RESULT_DISCARDED, "an exit inside a callback discards every session");
    expect(traced.events.contains(traceOf(HTS_BL_EV_PROFILE_DESTROYED, 0, "bystander")),
           "an exit inside a callback deletes the profiles");
    expect(traced.sinceDrop.isValid() && traced.sinceDrop.elapsed() >= profileCloseMinMs, "an exit inside a callback waits for the browser to close the profiles");
}

/// The application exits while forget() pumps, so forget() deletes the profiles once it returns.
static void testQuitInForget(QWidget *parent)
{
    Host other;
    other.parent = parent;
    hts_browser_login_request ro = request(&other, "bystander", "/home");
    api->open(&ro, nullptr);
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "forgotten", "/home");
    api->open(&r, nullptr);
    waitFor([&]() {
        return other.events.contains("open") && h.events.contains("open");
    });
    api->close(h.id, HTS_BL_CLOSE_HARVEST);
    QCoreApplication::processEvents(); // starts the harvest, which forget() waits for
    QTimer::singleShot(50, qApp, quitApp);
    traced.events.clear();
    expect(api->forget("forgotten", HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_OK, "forget() answers OK");
    expect(h.finished == 1 && other.finished == 1 && other.result == HTS_BL_RESULT_DISCARDED,
           "an exit inside forget() ends every session");
    expect(traced.events.contains(traceOf(HTS_BL_EV_PROFILE_DESTROYED, 0, "bystander")),
           "an exit inside forget() deletes the other profiles once it returns");
}

/// The application exits during a popup's alert, so the teardown waits for the box to return.
static void testQuitInAlert(QApplication &app, QWidget *parent)
{
    Host h;
    h.parent = parent;
    hts_browser_login_request r = request(&h, "alertquit", "/alertpop");
    api->open(&r, nullptr);
    int finishedInside = -1;
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    BoxRescue rescue(parent, ", for a quit during an alert");
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &poll, [&]() {
        if (jsDialogs(parent).isEmpty()) {
            return;
        }

        poll.stop();
        traced.events.clear();
        quitApp();
        finishedInside = h.finished;
    });
    poll.start(50);
    QTimer::singleShot(60000, &app, []() {
        QCoreApplication::exit(3);
    });
    expect(app.exec() == 0 && finishedInside == 0, "the quit teardown waits for the alert box to return");
    expect(h.finished == 1 && h.result == HTS_BL_RESULT_DISCARDED, "quitting during an alert discards the login");
    expect(traced.events.contains(traceOf(HTS_BL_EV_PROFILE_DESTROYED, 0, "alertquit")),
           "quitting during an alert deletes the profile");
    expect(traced.sinceDrop.isValid() && traced.sinceDrop.elapsed() >= profileCloseMinMs,
           "quitting during an alert waits for the browser to close the profile");
}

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
    expect(traced.sinceDrop.isValid() && traced.sinceDrop.elapsed() >= profileCloseMinMs, "quitting waits for the browser to close the profiles");
}

/// quit() closes the windows first, so a shown login window cancels it, but a hidden one during the settle does not.
static void testAppQuit(QApplication &app, QWidget *parent)
{
    Host shown, settling;
    shown.parent = parent;
    settling.parent = parent;
    hts_browser_login_request rs = request(&shown, "appquit", "/home");
    hts_browser_login_request rt{};
    api->open(&rs, nullptr);
    expect(waitFor([&]() {
        return shown.events.contains("open");
    }), "the quit session opens");
    bool kept = false;
    bool hidden = false;
    // The context cancels the timers when this function returns, so they never touch its dead locals.
    QObject scope;
    QTimer::singleShot(0, &app, []() {
        QCoreApplication::quit();
    });
    // Runs only if the quit was cancelled.
    QTimer::singleShot(1000, &scope, [&]() {
        kept = true;
        expect(shown.finished == 1 && shown.result == HTS_BL_RESULT_DONE_WINDOW,
               "the cancelled quit's close harvests the shown login");
        // The quit's close can replace the parent's native window, so take its handle now.
        rt = request(&settling, "appquit", "/home");
        api->open(&rt, nullptr);
        QTimer *poll = new QTimer(&scope);
        QObject::connect(poll, &QTimer::timeout, poll, [&, poll]() {
            if (settling.events.contains("open")) {
                poll->deleteLater();
                QDialog *w = windowOf(parent);
                button(w, "Done")->click();
                hidden = !w->isVisible() && settling.finished == 0;
                QCoreApplication::quit();
            }
        });
        poll->start(50);
    });
    QTimer::singleShot(30000, &scope, []() {
        QCoreApplication::exit(3);
    });
    const int code = app.exec();

    // Under the filter the login is not modal, so quit() may close the parent before it and go through.
    if (blockByFilter && !kept) {
        std::fprintf(stderr, "NOTE: under the filter, quit() went through with the login shown\n");
        expect(shown.finished == 1, "the quit ends the shown login once");
        return;
    }

    expect(kept && shown.finished == 1, "quit() is cancelled while the login window is shown");
    expect(code == 0 && hidden, "quit() goes through while the login window is hidden for its settle");
    expect(settling.finished == 1 && settling.result == HTS_BL_RESULT_DONE_BUTTON, "the settling login ends once");
}

int main(int argc, char **argv)
{
    qInstallMessageHandler(watchWarnings);
    QApplication app(argc, argv);
    QTcpServer server;
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&server]() {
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

    if (argc > 1 && QByteArray(argv[1]) == "--login-and-quit") {
        return loginAndQuit(app, app.arguments().mid(2));
    }

    if (argc > 1 && QByteArray(argv[1]) == "--absent-runtime") {
        return testAbsentRuntime();
    }

    QWidget *parent = new QWidget();
    QPushButton *probe = new QPushButton("probe", parent);
    probe->setObjectName("probe");
    probe->setGeometry(0, 0, 100, 30);
    QObject::connect(probe, &QPushButton::clicked, probe, []() {
        parentClicks++;
    });
    parent->resize(200, 100);
    parent->show();
    parentInput = new InputCounter(parent);
    expect(clickParent(parent) == 1, "a click reaches the parent");
    expect(keyAndWheelParent(parent) == 2, "a key and a wheel reach the parent");
    expect(clickParentButton(parent) == 1, "a click reaches the parent's button");

    // Each mode runs alone in its own process.
    const QByteArray mode = argc > 1 ? QByteArray(argv[1]) : QByteArray();

    // The event filters, which macOS runs in every mode.
    if (mode == "--filter-block") {
        qtBrowserLoginBlockByFilter(true);
        blockByFilter = true;
        configure();
        testDone(parent);
        testShortcuts();
        testParentClose();
        testToolWindows();
        testGrandparent();
        testImeAndDrop();
        expect(windowOf(parent) == nullptr, "no login window is left");
        tapi->configure(nullptr);
        delete parent;
        std::printf("%d failure(s)\n", failures);
        return exitCode();
    }

    if (mode == "--run-exit" || mode == "--quit" || mode == "--quit-in-callback" || mode == "--quit-in-forget"
            || mode == "--quit-while-open" || mode == "--quit-in-alert" || mode == "--foreign-parent") {
        configure();

        if (mode == "--foreign-parent") {
            expect(QGuiApplication::platformName() != "offscreen", "the foreign-parent checks run on a real platform");
            testForeignParent();
            testForeignParentAfterWipe(parent);
            testParentAfterWipe(parent);
        } else if (mode == "--run-exit") {
            testRunAppExit(parent);
        } else if (mode == "--quit") {
            testQuitTeardown(app, parent);
        } else if (mode == "--quit-while-open") {
            testAppQuit(app, parent);
        } else if (mode == "--quit-in-alert") {
            testQuitInAlert(app, parent);
        } else if (mode == "--quit-in-forget") {
            testQuitInForget(parent);
        } else {
            testQuitInCallback(app, parent);
        }

        expect(windowOf(parent) == nullptr, "no login window is left");
        tapi->configure(nullptr);
        delete parent;
        std::printf("%d failure(s)\n", failures);
        return exitCode();
    }

    testTables();
    configure();
    testDone(parent);
    testDoneBeforeCommit(parent, false);
    testDoneBeforeCommit(parent, true);
    testFinalUrlIsLastPage(parent);
    testNoAddress(parent, false);
    testNoAddress(parent, true);
    testReentrancy(parent);
    testRun(parent);
    testWindowClose(parent);
    testViewSizeAndCloseMode(parent);
    testStatusKeepsViewSize(parent);
    testFileDrop(parent);
    testPopup(parent);
    testPopupSignIn(parent, "/signin");
    testPopupSignIn(parent, "/blanksignin");
    testPopupStaysOnWeb(parent);
    testBadPopup(parent);
    testAlerts(parent);
    testClear(parent);
    testForget(parent);
    testDefaultProfile(parent);
    testSites(parent);
    testCookieChanges(parent);
    testExpiredCookie(parent);
    testClearForgetsSites(parent);
    testFinalUrlEncoded(parent);
    testParentGone();
    testParentGoneInAlert();
    testFreshInsideSignal(parent);
    testKeep(parent);
    testDiskClear(parent);
    testClearRetriesLockedGen(parent);
    testClosedFolder(parent);
    testAliasedFolder(parent);
    testWipeAfterQueuedDone(parent);
    testDiscardInClear(parent);
    testShortcuts();
    testParentClose();
    testPopupsBeforeOpen();
    testPopupDeletesParent();
    testPopupIgnoresClose();
    testPopupChain();
    testToolWindows();
    testGrandparent();

    if (!blockByFilter) {
        testModalStacking();
        testWipeKeepsStacking();
    }

    testImeAndDrop();
    testParentAfterWipe(parent);
    testInfoDeletesParent();
    testForeignParent();
    testForeignParentAfterWipe(parent);
    expect(windowOf(parent) == nullptr, "no login window is left");
    tapi->configure(nullptr);
    delete parent;
    expect(!profileWarned, "no profile outlived its pages");
    std::printf("%d failure(s)\n", failures);
    return exitCode();
}
