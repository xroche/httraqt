// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The Qt WebEngine backend of httrack's browser-login API (htsbrowserlogin.h). Everything runs on the GUI thread
// except close() and available(). See the "Final API" rules in that header for the order of callbacks.

#include "includes/qtbrowserlogin.h"
#include "includes/loginbundle.h"

#include <QCloseEvent>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QNetworkCookie>
#include <QPointer>
#include <QPushButton>
#include <QSet>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QWebEngineCertificateError>
#include <QWebEngineCookieStore>
#include <QWebEngineLoadingInfo>
#include <QWebEngineNewWindowRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>
#include <atomic>
#include <climits>
#include <cstring>
#include <vector>

#ifndef HTS_BROWSER_LOGIN_TEST
// The trace calls compile to nothing without the test table.
#define HTS_BL_EV_OPEN 0
#define HTS_BL_EV_NAV_START 1
#define HTS_BL_EV_NAV_DONE 2
#define HTS_BL_EV_COOKIE 3
#define HTS_BL_EV_CLEAR 4
#define HTS_BL_EV_CLOSE 5
#define HTS_BL_EV_PROFILE_CREATED 6
#define HTS_BL_EV_PROFILE_DESTROYED 7
#define HTS_BL_EV_RENDERER_CRASH 8
#endif

namespace
{

/// The longest a cookie arrives after the page that set it, as the old login window waited.
const int settleMs = 300;

enum class State { Open, Ending };

struct Profile {
    QString key;
    int32_t mode = HTS_BL_PROFILE_MEMORY;
    QString folder; // KEEP and FRESH only
    QByteArray name;
    bool owned = false; // the private profile of one window
    QWebEngineProfile *web = nullptr;
    QMap<QString, QNetworkCookie> jar;
    bool clearing = false;
};

struct Session {
    hts_browser_login_id id = 0;
    Profile *profile = nullptr;
    QPointer<QWidget> parent;
    QStringList texts;
    QUrl start;
    void *ctx = nullptr;
    hts_browser_login_event_fn onOpen = nullptr;
    hts_browser_login_event_fn onHelp = nullptr;
    hts_browser_login_clear_fn onClear = nullptr;
    hts_browser_login_page_fn onPage = nullptr;
    hts_browser_login_info_fn onInfo = nullptr;
    hts_browser_login_cookie_fn onCookie = nullptr;
    hts_browser_login_finished_fn onFinished = nullptr;
    State state = State::Open;
    int32_t result = HTS_BL_RESULT_NONE;
    bool opened = false; // on_open was delivered
    QPointer<QDialog> window;
    QWebEngineView *view = nullptr;
    QWebEnginePage *page = nullptr;
    QLineEdit *address = nullptr;
    QLabel *status = nullptr;
    QStringList sites;
    QString finalUrl;
    QString userAgent;
    QString windowSize;
    QElapsedTimer harvestClock;
    QByteArray automation;
    QByteArray donePrefix;
    QEventLoop *runLoop = nullptr;
    int32_t *runResult = nullptr;
};

struct Backend {
    QObject *poster = nullptr; // lives on the GUI thread, for posted work
    hts_browser_login_id nextId = 1;
    QMap<hts_browser_login_id, Session *> sessions;
    QMap<QString, Profile *> profiles;
    QSet<QString> pendingDelete; // folders a forget() could not delete yet
    QSet<QString> forgetting;
    int callbackDepth = 0;
    int traceInApi = 0;
    int apiDepth = 0;
    bool pumping = false;
    std::atomic<int> forceAbsent{0};
#ifdef HTS_BROWSER_LOGIN_TEST
    hts_browser_login_trace_fn trace = nullptr;
    void *traceCtx = nullptr;
#endif
    int32_t width = 0;
    int32_t height = 0;
    QByteArray acceptLanguage;
    QByteArray userAgent;
    QByteArray automation;
    QByteArray donePrefix;
};

/// Never freed, so no static destructor touches Qt after the QApplication is gone.
Backend &bk()
{
    static Backend *b = new Backend;
    return *b;
}

bool onGuiThread()
{
    return QCoreApplication::instance() != nullptr && QThread::currentThread() == QCoreApplication::instance()->thread();
}

/// May a pumping call (run, cookies, forget, screenshot) start now?
bool mayPump()
{
    return onGuiThread() && bk().callbackDepth == 0 && !bk().pumping;
}

template <typename F> void callback(F f)
{
    bk().callbackDepth++;
    f();
    bk().callbackDepth--;
}

void trace(hts_browser_login_id id, int32_t event, const QString &url = QString(), int32_t status = 0,
           const QString &detail = QString())
{
#ifdef HTS_BROWSER_LOGIN_TEST
    Backend &b = bk();

    if (b.trace == nullptr) {
        return;
    }

    const QByteArray u = url.toUtf8();
    const QByteArray d = detail.toUtf8();
    const bool inApi = b.apiDepth > 0;
    b.traceInApi += inApi ? 1 : 0;
    callback([&]() {
        b.trace(b.traceCtx, id, event, url.isNull() ? nullptr : u.constData(), status,
                detail.isNull() ? nullptr : d.constData());
    });
    b.traceInApi -= inApi ? 1 : 0;
#else
    (void) id;
    (void) event;
    (void) url;
    (void) status;
    (void) detail;
#endif
}

Session *findSession(hts_browser_login_id id)
{
    return bk().sessions.value(id, nullptr);
}

QList<Session *> sessionsOn(const Profile *p)
{
    QList<Session *> list;

    for (Session *s : bk().sessions) {
        if (s->profile == p) {
            list.append(s);
        }
    }

    return list;
}

QString cookieKey(const QNetworkCookie &c)
{
    return c.domain() + "\t" + c.path() + "\t" + QString::fromUtf8(c.name());
}

/// One cookie in the API's layout, with the strings it points to.
struct CookieCopy {
    QByteArray name, value, domain, path;
    hts_browser_login_cookie c;
};

std::vector<CookieCopy> copyCookies(const QList<QNetworkCookie> &list)
{
    std::vector<CookieCopy> out(static_cast<size_t>(list.size()));

    for (qsizetype i = 0; i < list.size(); i++) {
        const QNetworkCookie &q = list.at(i);
        CookieCopy &k = out[static_cast<size_t>(i)];
        k.name = q.name();
        k.value = q.value();
        k.domain = q.domain().toUtf8();
        k.path = q.path().toUtf8();
        std::memset(&k.c, 0, sizeof(k.c));
        k.c.size = sizeof(k.c);
        k.c.secure = q.isSecure() ? 1 : 0;
        k.c.expires = q.isSessionCookie() ? -1 : q.expirationDate().toSecsSinceEpoch();
        k.c.name = k.name.constData();
        k.c.value = k.value.constData();
        k.c.domain = k.domain.constData();
        k.c.path = k.path.constData();
        k.c.http_only = q.isHttpOnly() ? 1 : 0;
        k.c.host_only = q.domain().startsWith('.') ? 0 : 1;

        switch (q.sameSitePolicy()) {
        case QNetworkCookie::SameSite::None:
            k.c.same_site = HTS_BL_SAMESITE_NONE;
            break;

        case QNetworkCookie::SameSite::Lax:
            k.c.same_site = HTS_BL_SAMESITE_LAX;
            break;

        case QNetworkCookie::SameSite::Strict:
            k.c.same_site = HTS_BL_SAMESITE_STRICT;
            break;

        default:
            k.c.same_site = HTS_BL_SAMESITE_UNKNOWN;
            break;
        }
    }

    return out;
}

/// Returns "scheme://host[:port]" for an http or https URL, else "".
QString siteOf(const QUrl &u)
{
    const QString scheme = u.scheme().toLower();

    if ((scheme != "http" && scheme != "https") || u.host().isEmpty()) {
        return QString();
    }

    QUrl s;
    s.setScheme(scheme);
    s.setHost(u.host());
    s.setPort(u.port());
    return s.toString();
}

void addSite(Session *s, const QUrl &u)
{
    const QString site = siteOf(u);

    if (!site.isEmpty() && !s->sites.contains(site)) {
        s->sites.append(site);
    }
}

void makeWeb(Profile *p, hts_browser_login_id id)
{
    if (p->mode == HTS_BL_PROFILE_MEMORY) {
        // A profile with no storage name is off the record: nothing reaches the disk.
        p->web = new QWebEngineProfile();
    } else {
        const QByteArray hash = QCryptographicHash::hash(p->folder.toUtf8(), QCryptographicHash::Sha1).toHex();
        p->web = new QWebEngineProfile("login-" + QString::fromLatin1(hash));
        p->web->setPersistentStoragePath(p->folder);
        p->web->setCachePath(p->folder + "/cache");
    }

    Backend &b = bk();

    if (!b.userAgent.isEmpty()) {
        p->web->setHttpUserAgent(QString::fromUtf8(b.userAgent));
    }

    if (!b.acceptLanguage.isEmpty()) {
        p->web->setHttpAcceptLanguage(QString::fromUtf8(b.acceptLanguage));
    }

    QWebEngineCookieStore *store = p->web->cookieStore();
    QObject::connect(store, &QWebEngineCookieStore::cookieAdded, p->web, [p](const QNetworkCookie & c) {
        p->jar.insert(cookieKey(c), c);

        for (Session *s : sessionsOn(p)) {
            trace(s->id, HTS_BL_EV_COOKIE, QString(), 0, QString::fromUtf8(c.name()));
        }
    });
    QObject::connect(store, &QWebEngineCookieStore::cookieRemoved, p->web, [p](const QNetworkCookie & c) {
        p->jar.remove(cookieKey(c));
    });

    if (p->mode != HTS_BL_PROFILE_MEMORY) {
        store->loadAllCookies();
    }

    trace(id, HTS_BL_EV_PROFILE_CREATED, QString(), 0, QString::fromUtf8(p->name));
}

/// Deletes the profile's browser side. Every page on it must be gone.
void dropWeb(Profile *p, hts_browser_login_id id)
{
    delete p->web;
    p->web = nullptr;
    p->jar.clear();
    trace(id, HTS_BL_EV_PROFILE_DESTROYED, QString(), 0, QString::fromUtf8(p->name));
}

/// Does FOLDER no longer exist, after one try to delete it?
bool removeFolder(const QString &folder)
{
    QDir d(folder);
    return !d.exists() || (d.removeRecursively() && !d.exists());
}

void ensureOpen(Session *s)
{
    if (s->opened) {
        return;
    }

    s->opened = true;

    if (s->onOpen != nullptr) {
        callback([s]() {
            s->onOpen(s->ctx, s->id);
        });
    }
}

void info(Session *s, const char *key, const QString &value)
{
    if (s->onInfo != nullptr) {
        const QByteArray v = value.toUtf8();
        callback([s, key, &v]() {
            s->onInfo(s->ctx, key, v.constData());
        });
    }
}

void buildPage(Session *s, const QUrl &url);

/// Runs the end sequence of S, which must be ending, then deletes it.
void finish(Session *s, int32_t result)
{
    Backend &b = bk();
    const hts_browser_login_id id = s->id;
    s->state = State::Ending;
    ensureOpen(s);

    if (s->view != nullptr) {
        s->finalUrl = s->view->url().toString();
    }

    if (s->profile->web != nullptr) {
        s->userAgent = s->profile->web->httpUserAgent();
    }

    if (!s->window.isNull()) {
        s->windowSize = QString("%1x%2").arg(s->window->width()).arg(s->window->height());
    }

    const bool harvested = result == HTS_BL_RESULT_DONE_BUTTON || result == HTS_BL_RESULT_DONE_WINDOW
                           || result == HTS_BL_RESULT_DONE_HOST;
    const std::vector<CookieCopy> cookies = copyCookies(harvested ? s->profile->jar.values() : QList<QNetworkCookie>());

    // The page goes before its profile.
    delete s->window.data();
    s->view = nullptr;
    s->page = nullptr;

    if (s->profile->owned) {
        Profile *p = s->profile;
        dropWeb(p, id);
        b.profiles.remove(p->key);
        delete p;
        s->profile = nullptr;
    }

    trace(id, HTS_BL_EV_CLOSE, QString(), result);

    if (s->onPage != nullptr) {
        for (const QString &site : s->sites) {
            const QByteArray u = site.toUtf8();
            int32_t more = 0;
            callback([s, &u, &more]() {
                more = s->onPage(s->ctx, u.constData());
            });

            if (more == 0) {
                break;
            }
        }
    }

    info(s, "user-agent", s->userAgent);
    info(s, "final-url", s->finalUrl);
    info(s, "window-size", s->windowSize);

    if (s->onCookie != nullptr) {
        for (const CookieCopy &k : cookies) {
            int32_t more = 0;
            callback([s, &k, &more]() {
                more = s->onCookie(s->ctx, &k.c);
            });

            if (more == 0) {
                break;
            }
        }
    }

    // From here on, its id answers NO_SESSION.
    b.sessions.remove(id);
    callback([s, result]() {
        s->onFinished(s->ctx, s->id, result);
    });

    if (s->runResult != nullptr) {
        *s->runResult = result;
    }

    if (s->runLoop != nullptr) {
        s->runLoop->quit();
    }

    delete s;
}

void harvestStep(hts_browser_login_id id)
{
    Session *s = findSession(id);

    if (s == nullptr || s->state != State::Ending) {
        return;
    }

    if (s->harvestClock.elapsed() >= HTS_BL_HARVEST_MAX_MS) {
        finish(s, HTS_BL_RESULT_BROWSER_GONE);
    } else if (s->profile->clearing) {
        QTimer::singleShot(50, bk().poster, [id]() {
            harvestStep(id);
        });
    } else {
        finish(s, s->result);
    }
}

/// Starts the harvest of S, which ends it with RESULT once the last cookies had time to arrive.
void harvest(Session *s, int32_t result)
{
    if (s->state != State::Open) {
        return;
    }

    s->state = State::Ending;
    s->result = result;
    s->harvestClock.start();

    if (!s->window.isNull()) {
        s->window->hide();
    }

    const hts_browser_login_id id = s->id;
    QTimer::singleShot(settleMs, bk().poster, [id]() {
        harvestStep(id);
    });
}

void discard(Session *s)
{
    if (s->state != State::Open) {
        return;
    }

    s->state = State::Ending;

    if (!s->window.isNull()) {
        s->window->hide();
    }

    finish(s, HTS_BL_RESULT_DISCARDED);
}

/// Empties P: every page on it goes, then its whole storage, then every open window reloads its page signed out.
void wipe(Profile *p, hts_browser_login_id id)
{
    p->clearing = true;
    QList<QPair<Session *, QUrl>> reload;

    for (Session *s : sessionsOn(p)) {
        if (s->page == nullptr) {
            continue;
        }

        const QUrl url = s->view->url().isEmpty() ? loginTypedUrl(s->address->text()) : s->view->url();
        reload.append(qMakePair(s, url));
        delete s->view;
        s->view = nullptr;
        delete s->page;
        s->page = nullptr;
    }

    dropWeb(p, id);
    bool gone = p->mode == HTS_BL_PROFILE_MEMORY || removeFolder(p->folder);
    makeWeb(p, id);

    if (!gone) {
        // The browser still holds a file: at least no cookie survives.
        p->web->cookieStore()->deleteAllCookies();
        p->web->clearHttpCache();
    }

    for (const QPair<Session *, QUrl> &r : reload) {
        buildPage(r.first, r.second);
    }

    p->clearing = false;
}

void clearClicked(hts_browser_login_id id)
{
    Session *s = findSession(id);

    if (s == nullptr || s->state != State::Open || s->profile->clearing) {
        return;
    }

    Profile *p = s->profile;

    for (Session *o : sessionsOn(p)) {
        if (o->state != State::Open) {
            return; // no Clear during a harvest
        }
    }

    p->clearing = true;
    ensureOpen(s);
    trace(id, HTS_BL_EV_CLEAR);

    if (s->onClear != nullptr) {
        const std::vector<CookieCopy> cookies = copyCookies(p->jar.values());
        std::vector<const hts_browser_login_cookie *> ptrs;

        for (const CookieCopy &k : cookies) {
            ptrs.push_back(&k.c);
        }

        callback([s, &ptrs]() {
            s->onClear(s->ctx, s->id, ptrs.data(), ptrs.size());
        });
    }

    wipe(p, id);
}

class LoginWindow : public QDialog
{
    public:
        LoginWindow(hts_browser_login_id id, QWidget *parent) : QDialog(parent), sid(id)
        {
            setObjectName(QStringLiteral("BrowserLoginWindow"));
        }

        void reject() override
        {
            // Escape, like the close button, harvests.
            closed();
        }

    protected:
        void closeEvent(QCloseEvent *e) override
        {
            e->ignore();
            closed();
        }

    private:
        void closed()
        {
            if (Session *s = findSession(sid)) {
                harvest(s, HTS_BL_RESULT_DONE_WINDOW);
            }
        }

        hts_browser_login_id sid;
};

void buildPage(Session *s, const QUrl &url)
{
    const hts_browser_login_id id = s->id;
    s->page = new QWebEnginePage(s->profile->web, s->window);
    s->view = new QWebEngineView(s->window);
    s->view->setPage(s->page);
    // Below the address bar and the message.
    static_cast<QVBoxLayout *>(s->window->layout())->insertWidget(2, s->view, 1);

    QObject::connect(s->view, &QWebEngineView::urlChanged, s->page, [id](const QUrl & u) {
        Session *t = findSession(id);

        if (t == nullptr || t->state != State::Open) {
            return;
        }

        t->address->setText(u.toString());
        addSite(t, u);

        if (!t->donePrefix.isEmpty() && u.toString().toUtf8().startsWith(t->donePrefix)) {
            harvest(t, HTS_BL_RESULT_DONE_BUTTON);
        }
    });
    QObject::connect(s->page, &QWebEnginePage::loadingChanged, s->page, [id](const QWebEngineLoadingInfo & li) {
        Session *t = findSession(id);

        if (t == nullptr) {
            return;
        }

        if (li.status() == QWebEngineLoadingInfo::LoadStartedStatus) {
            trace(id, HTS_BL_EV_NAV_START, li.url().toString());
            return;
        }

        if (li.status() == QWebEngineLoadingInfo::LoadStoppedStatus) {
            return;
        }

        const bool http = li.errorDomain() == QWebEngineLoadingInfo::HttpStatusCodeDomain;

        if (li.status() == QWebEngineLoadingInfo::LoadSucceededStatus || http) {
            addSite(t, li.url());
        }

        trace(id, HTS_BL_EV_NAV_DONE, li.url().toString(), http ? li.errorCode() : -1);

        if (li.status() == QWebEngineLoadingInfo::LoadSucceededStatus && !t->automation.isEmpty() && t->page != nullptr) {
            t->page->runJavaScript(QString::fromUtf8(t->automation));
        }
    });
    QObject::connect(s->page, &QWebEnginePage::certificateError, s->page, [id](const QWebEngineCertificateError & e) {
        Session *t = findSession(id);

        if (t == nullptr) {
            return;
        }

        // Left unanswered, the error is refused, so the browser shows its own error page.
        t->status->setText(t->texts.at(HTS_BL_TEXT_TLS_ERROR) + " " + e.url().host() + ": " + e.description());
        ensureOpen(t);
        info(t, "tls-error", e.url().host() + " " + e.description());
    });
    QObject::connect(s->page, &QWebEnginePage::renderProcessTerminated, s->page,
    [id](QWebEnginePage::RenderProcessTerminationStatus st, int) {
        Session *t = findSession(id);

        if (t == nullptr || st == QWebEnginePage::NormalTerminationStatus) {
            return;
        }

        t->status->setText(t->texts.at(HTS_BL_TEXT_CRASH));
        trace(id, HTS_BL_EV_RENDERER_CRASH);
        ensureOpen(t);
        info(t, "renderer-crash", QString());
    });
    QObject::connect(s->page, &QWebEnginePage::newWindowRequested, s->page, [id](QWebEngineNewWindowRequest & r) {
        // Popups open in the same window.
        if (Session *t = findSession(id)) {
            if (t->page != nullptr) {
                t->page->load(r.requestedUrl());
            }
        }
    });

    if (url.isEmpty()) {
        s->view->setUrl(QUrl(QStringLiteral("about:blank")));
    } else {
        s->view->load(url);
    }
}

void buildWindow(Session *s, int w, int h)
{
    const hts_browser_login_id id = s->id;
    LoginWindow *win = new LoginWindow(id, s->parent);
    s->window = win;

    if (s->parent != nullptr) {
        // Modal to the parent without disabling it, so the host's own dialogs still work.
        win->setWindowModality(Qt::WindowModal);
    }

    win->setWindowTitle(s->texts.at(HTS_BL_TEXT_TITLE));
    win->resize(w, h);

    s->address = new QLineEdit(s->start.toString(), win);
    QPushButton *go = new QPushButton(s->texts.at(HTS_BL_TEXT_GO), win);
    QPushButton *clear = new QPushButton(s->texts.at(HTS_BL_TEXT_CLEAR), win);
    QLabel *message = new QLabel(s->texts.at(HTS_BL_TEXT_MESSAGE), win);
    message->setWordWrap(true);
    message->setVisible(!message->text().isEmpty());
    s->status = new QLabel(win);
    s->status->setWordWrap(true);
    QPushButton *help = new QPushButton(s->texts.at(HTS_BL_TEXT_HELP), win);
    help->setVisible(s->onHelp != nullptr);
    QPushButton *done = new QPushButton(s->texts.at(HTS_BL_TEXT_DONE), win);

    // Enter belongs to the address and to the page, so no button may take it.
    for (QPushButton *b : {
                go, clear, help, done
            }) {
        b->setAutoDefault(false);
    }

    QVBoxLayout *layout = new QVBoxLayout(win);
    QHBoxLayout *bar = new QHBoxLayout();
    bar->addWidget(s->address, 1);
    bar->addWidget(go);
    bar->addWidget(clear);
    layout->addLayout(bar);
    layout->addWidget(message);
    layout->addWidget(s->status);
    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->addWidget(help);
    buttons->addWidget(done, 1);
    layout->addLayout(buttons);

    const auto openAddress = [id]() {
        Session *t = findSession(id);
        const QUrl typed = t == nullptr ? QUrl() : loginTypedUrl(t->address->text());

        if (!typed.isEmpty() && t->page != nullptr) {
            t->view->load(typed);
        }
    };
    QObject::connect(s->address, &QLineEdit::returnPressed, win, openAddress);
    QObject::connect(go, &QPushButton::clicked, win, openAddress);
    QObject::connect(clear, &QPushButton::clicked, win, [id]() {
        clearClicked(id);
    });
    QObject::connect(help, &QPushButton::clicked, win, [id]() {
        Session *t = findSession(id);

        if (t != nullptr && t->state == State::Open && t->onHelp != nullptr) {
            ensureOpen(t);
            callback([t]() {
                t->onHelp(t->ctx, t->id);
            });
        }
    });
    QObject::connect(done, &QPushButton::clicked, win, [id]() {
        if (Session *t = findSession(id)) {
            harvest(t, HTS_BL_RESULT_DONE_BUTTON);
        }
    });
    // The host broke its duty and destroyed the parent first: the session ends with no cookies.
    QObject::connect(win, &QObject::destroyed, bk().poster, [id]() {
        Session *t = findSession(id);

        if (t != nullptr && t->state == State::Open) {
            t->state = State::Ending;
            t->view = nullptr;
            t->page = nullptr;
            QTimer::singleShot(0, bk().poster, [id]() {
                if (Session *u = findSession(id)) {
                    finish(u, HTS_BL_RESULT_BROWSER_GONE);
                }
            });
        }
    });

    buildPage(s, s->start);
    win->show();
}

bool validMode(int32_t mode)
{
    return mode == HTS_BL_PROFILE_KEEP || mode == HTS_BL_PROFILE_FRESH || mode == HTS_BL_PROFILE_MEMORY;
}

/// The folder a KEEP or FRESH profile named NAME uses.
QString folderOf(const char *name)
{
    if (name != nullptr && *name != '\0') {
        return QDir::cleanPath(QDir(QString::fromUtf8(name)).absolutePath());
    }

    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/browser-login";
}

QString keyOf(const char *name, int32_t mode)
{
    if (mode == HTS_BL_PROFILE_MEMORY) {
        return "memory:" + QString::fromUtf8(name == nullptr ? "" : name);
    }

    return "disk:" + folderOf(name);
}

/// Pumps the event loop for at most MS, or until DONE holds.
template <typename F> void pump(int ms, F done)
{
    QDeadlineTimer deadline(ms);

    while (!done() && !deadline.hasExpired()) {
        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 20);
    }
}

const char *const englishTexts[] = {
    "Log in", "Go", "Done", "Clear login", "Help", "Certificate error:", "The page crashed. Done still keeps the login.",
    ""
};

int32_t HTS_BL_CALL blAvailable(char *version, size_t versionSize)
{
    if (version != nullptr && versionSize > 0) {
        const char *v = qWebEngineChromiumVersion();
        const size_t n = qMin(std::strlen(v), versionSize - 1);
        std::memcpy(version, v, n);
        version[n] = '\0';
    }

    return bk().forceAbsent.load() != 0 ? 0 : 1;
}

hts_browser_login_id HTS_BL_CALL blOpen(const hts_browser_login_request *request, int32_t *result)
{
    int32_t dummy = 0;
    int32_t &res = result != nullptr ? *result : dummy;
    Backend &b = bk();

    if (!onGuiThread() || b.traceInApi > 0 || b.poster == nullptr) {
        res = HTS_BL_RESULT_BUSY;
        return 0;
    }

    if (request == nullptr || request->size < HTS_BL_REQUEST_SIZE_1 || request->on_finished == nullptr
            || !validMode(request->profile_mode) || (request->text_count > 0 && request->texts == nullptr)
            || request->width < 0 || request->height < 0) {
        res = HTS_BL_RESULT_BAD_REQUEST;
        return 0;
    }

    if (b.forceAbsent.load() != 0) {
        res = HTS_BL_RESULT_NO_RUNTIME;
        return 0;
    }

    const hts_browser_login_id id = b.nextId++;
    const bool owned = request->profile_mode == HTS_BL_PROFILE_MEMORY && request->profile == nullptr;
    const QString key = owned ? "private:" + QString::number(id) : keyOf(request->profile, request->profile_mode);

    if (b.forgetting.contains(key)) {
        res = HTS_BL_RESULT_BUSY;
        return 0;
    }

    Profile *p = b.profiles.value(key, nullptr);

    b.apiDepth++;

    if (p == nullptr) {
        p = new Profile;
        p->key = key;
        p->mode = request->profile_mode == HTS_BL_PROFILE_MEMORY ? HTS_BL_PROFILE_MEMORY : HTS_BL_PROFILE_KEEP;
        p->owned = owned;
        p->name = request->profile == nullptr ? QByteArray() : QByteArray(request->profile);

        if (p->mode != HTS_BL_PROFILE_MEMORY) {
            p->folder = folderOf(request->profile);
            // A folder a forget() left behind holds a login, and FRESH starts empty.
            const bool mustGo = b.pendingDelete.contains(p->folder) || request->profile_mode == HTS_BL_PROFILE_FRESH;

            if (mustGo && !removeFolder(p->folder)) {
                delete p;
                b.apiDepth--;
                res = HTS_BL_RESULT_BUSY;
                return 0;
            }

            b.pendingDelete.remove(p->folder);
        }

        b.profiles.insert(key, p);
        makeWeb(p, id);
    } else if (request->profile_mode == HTS_BL_PROFILE_FRESH && !p->clearing) {
        wipe(p, id);
    }

    Session *s = new Session;
    s->id = id;
    s->profile = p;
    s->parent = static_cast<QWidget *>(request->parent);
    s->start = request->url == nullptr ? QUrl() : loginTypedUrl(QString::fromUtf8(request->url));

    for (size_t i = 0; i < sizeof(englishTexts) / sizeof(englishTexts[0]); i++) {
        const char *t = i < request->text_count ? request->texts[i] : nullptr;
        s->texts.append(QString::fromUtf8(t != nullptr ? t : englishTexts[i]));
    }

    s->ctx = request->ctx;
    s->onOpen = request->on_open;
    s->onHelp = request->on_help;
    s->onClear = request->on_clear;
    s->onPage = request->on_page;
    s->onInfo = request->on_info;
    s->onCookie = request->on_cookie;
    s->onFinished = request->on_finished;
    s->automation = b.automation;
    s->donePrefix = b.donePrefix;
    b.sessions.insert(id, s);

    const int w = b.width > 0 ? b.width : request->width > 0 ? request->width : 900;
    const int h = b.height > 0 ? b.height : request->height > 0 ? request->height : 700;
    buildWindow(s, w, h);
    trace(id, HTS_BL_EV_OPEN, s->start.toString());
    b.apiDepth--;

    // on_open comes at the first pump, never inside open().
    QTimer::singleShot(0, b.poster, [id]() {
        Session *t = findSession(id);

        if (t != nullptr) {
            ensureOpen(t);
        }
    });

    res = HTS_BL_RESULT_OK;
    return id;
}

int32_t HTS_BL_CALL blRun(const hts_browser_login_request *request)
{
    Backend &b = bk();

    if (!mayPump()) {
        return HTS_BL_RESULT_BUSY;
    }

    int32_t result = HTS_BL_RESULT_NONE;
    const hts_browser_login_id id = blOpen(request, &result);

    if (id == 0) {
        return result;
    }

    Session *s = findSession(id);
    QEventLoop loop;
    int32_t finished = HTS_BL_RESULT_NONE;
    s->runLoop = &loop;
    s->runResult = &finished;
    b.pumping = true;
    ensureOpen(s);

    // A quitting application stops every loop, but run() returns only after on_finished.
    while (finished == HTS_BL_RESULT_NONE) {
        loop.exec();
    }

    b.pumping = false;
    return finished;
}

void HTS_BL_CALL blClose(hts_browser_login_id id, int32_t mode)
{
    QObject *poster = bk().poster;

    if (QCoreApplication::instance() == nullptr || poster == nullptr) {
        return;
    }

    // Posted from any thread, so it runs after the current callback returns.
    QMetaObject::invokeMethod(poster, [id, mode]() {
        Session *s = findSession(id);

        if (s == nullptr || s->state != State::Open) {
            return;
        }

        if (mode == HTS_BL_CLOSE_DISCARD) {
            discard(s);
        } else if (mode == HTS_BL_CLOSE_HARVEST) {
            harvest(s, HTS_BL_RESULT_DONE_HOST);
        }
    }, Qt::QueuedConnection);
}

int32_t HTS_BL_CALL blCookies(const char *profile, int32_t mode, hts_browser_login_cookie_fn onCookie, void *ctx)
{
    Backend &b = bk();

    if (!mayPump()) {
        return HTS_BL_RESULT_BUSY;
    }

    if (onCookie == nullptr || !validMode(mode)) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    if (b.forceAbsent.load() != 0) {
        return HTS_BL_RESULT_NO_RUNTIME;
    }

    const QString key = keyOf(profile, mode);

    if (b.forgetting.contains(key) || (mode != HTS_BL_PROFILE_MEMORY && b.pendingDelete.contains(folderOf(profile)))) {
        return HTS_BL_RESULT_BUSY;
    }

    b.apiDepth++;
    b.pumping = true;
    QList<QNetworkCookie> list;
    Profile *p = b.profiles.value(key, nullptr);

    if (p != nullptr) {
        list = p->jar.values();
    } else if (mode != HTS_BL_PROFILE_MEMORY && QDir(folderOf(profile)).exists()) {
        // Read the folder through a profile of its own, until no cookie came for a settle time.
        Profile tmp;
        tmp.key = key;
        tmp.mode = HTS_BL_PROFILE_KEEP;
        tmp.folder = folderOf(profile);
        tmp.name = profile == nullptr ? QByteArray() : QByteArray(profile);
        makeWeb(&tmp, 0);
        QElapsedTimer quiet;
        quiet.start();
        qsizetype seen = 0;
        pump(HTS_BL_HARVEST_MAX_MS, [&]() {
            if (tmp.jar.size() != seen) {
                seen = tmp.jar.size();
                quiet.restart();
            }

            return quiet.elapsed() >= settleMs;
        });
        list = tmp.jar.values();
        dropWeb(&tmp, 0);
    }

    b.pumping = false;

    for (const CookieCopy &k : copyCookies(list)) {
        int32_t more = 0;
        callback([&]() {
            more = onCookie(ctx, &k.c);
        });

        if (more == 0) {
            break;
        }
    }

    b.apiDepth--;
    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL blForget(const char *profile, int32_t mode, uint32_t waitMs)
{
    Backend &b = bk();

    if (!mayPump()) {
        return HTS_BL_RESULT_BUSY;
    }

    if (!validMode(mode)) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    const QString key = keyOf(profile, mode);
    b.apiDepth++;
    b.pumping = true;
    b.forgetting.insert(key);
    Profile *p = b.profiles.value(key, nullptr);

    if (p != nullptr) {
        for (Session *s : sessionsOn(p)) {
            if (s->state == State::Open) {
                discard(s);
            }
        }

        // Harvests keep their own result, and the harvest bound ends them.
        pump(HTS_BL_HARVEST_MAX_MS + 1000, [p]() {
            return sessionsOn(p).isEmpty();
        });

        if (sessionsOn(p).isEmpty()) {
            dropWeb(p, 0);
            b.profiles.remove(key);
            delete p;
        }
    }

    int32_t result = HTS_BL_RESULT_OK;

    if (mode != HTS_BL_PROFILE_MEMORY) {
        const QString folder = folderOf(profile);
        bool gone = removeFolder(folder);
        pump(static_cast<int>(qMin<uint32_t>(waitMs, INT_MAX)), [&]() {
            return gone || (gone = removeFolder(folder));
        });

        if (gone) {
            b.pendingDelete.remove(folder);
        } else {
            b.pendingDelete.insert(folder);
            result = HTS_BL_RESULT_DEFERRED;
        }
    }

    b.forgetting.remove(key);
    b.pumping = false;
    b.apiDepth--;
    return result;
}

const hts_browser_login_api table = {
    sizeof(hts_browser_login_api), HTS_BROWSER_LOGIN_ABI, blAvailable, blOpen, blRun, blClose, blCookies, blForget
};

void makePoster()
{
    if (bk().poster == nullptr && QCoreApplication::instance() != nullptr) {
        bk().poster = new QObject();
        bk().poster->moveToThread(QCoreApplication::instance()->thread());
    }
}

#ifdef HTS_BROWSER_LOGIN_TEST
int32_t HTS_BL_CALL blConfigure(const hts_browser_login_test_config *config)
{
    Backend &b = bk();

    if (!onGuiThread() || b.callbackDepth > 0) {
        return HTS_BL_RESULT_BUSY;
    }

    if (config != nullptr && config->size < HTS_BL_TEST_CONFIG_SIZE_1) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    const auto text = [](const char *s) {
        return s == nullptr ? QByteArray() : QByteArray(s);
    };
    b.forceAbsent = config == nullptr ? 0 : config->force_absent;
    b.trace = config == nullptr ? nullptr : config->on_trace;
    b.traceCtx = config == nullptr ? nullptr : config->trace_ctx;
    b.width = config == nullptr ? 0 : config->width;
    b.height = config == nullptr ? 0 : config->height;
    b.acceptLanguage = config == nullptr ? QByteArray() : text(config->accept_language);
    b.userAgent = config == nullptr ? QByteArray() : text(config->user_agent);
    b.automation = config == nullptr ? QByteArray() : text(config->automation_script);
    b.donePrefix = config == nullptr ? QByteArray() : text(config->done_url_prefix);
    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL blCrashRenderer(hts_browser_login_id id)
{
    if (!onGuiThread()) {
        return HTS_BL_RESULT_BUSY;
    }

    Session *s = findSession(id);

    if (s == nullptr) {
        return HTS_BL_RESULT_NO_SESSION;
    }

    if (s->page != nullptr) {
        s->page->load(QUrl(QStringLiteral("chrome://crash")));
    }

    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL blStorage(const char *profile, int32_t mode, char *folder, size_t folderSize)
{
    if (!onGuiThread()) {
        return HTS_BL_RESULT_BUSY;
    }

    if (folder == nullptr || !validMode(mode)) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    // An off-the-record profile writes nothing, whatever persistentStoragePath() says.
    const QByteArray path = mode == HTS_BL_PROFILE_MEMORY ? QByteArray() : QDir::toNativeSeparators(folderOf(profile)).toUtf8();

    if (static_cast<size_t>(path.size()) >= folderSize) {
        return HTS_BL_RESULT_TOO_SMALL;
    }

    std::memcpy(folder, path.constData(), static_cast<size_t>(path.size()) + 1);
    return HTS_BL_RESULT_OK;
}

int32_t HTS_BL_CALL blScreenshot(hts_browser_login_id id, const char *pngPath)
{
    Backend &b = bk();

    if (!mayPump()) {
        return HTS_BL_RESULT_BUSY;
    }

    if (pngPath == nullptr) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    if (findSession(id) == nullptr) {
        return HTS_BL_RESULT_NO_SESSION;
    }

    b.pumping = true;
    // Gives the page a moment to paint.
    pump(200, []() {
        return false;
    });
    b.pumping = false;
    Session *s = findSession(id);

    if (s == nullptr || s->window.isNull()) {
        return HTS_BL_RESULT_NO_SESSION;
    }

    return s->window->grab().save(QString::fromUtf8(pngPath), "PNG") ? HTS_BL_RESULT_OK : HTS_BL_RESULT_BAD_REQUEST;
}

const hts_browser_login_test_api testTable = {
    sizeof(hts_browser_login_test_api), HTS_BROWSER_LOGIN_ABI, blConfigure, blCrashRenderer, blStorage, blScreenshot
};
#endif

} // namespace

const hts_browser_login_api *qtBrowserLoginTable(uint32_t abi)
{
    if (abi != HTS_BROWSER_LOGIN_ABI) {
        return nullptr;
    }

    makePoster();
    return &table;
}

#ifdef HTS_BROWSER_LOGIN_TEST
const hts_browser_login_test_api *qtBrowserLoginTestTable(uint32_t abi)
{
    if (abi != HTS_BROWSER_LOGIN_ABI) {
        return nullptr;
    }

    makePoster();
    return &testTable;
}
#endif
