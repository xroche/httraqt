// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Only close() and available() work off-thread.

#include "includes/qtbrowserlogin.h"
#include "includes/loginbundle.h"
#include "includes/qtbrowserlogin_filterblock.h"

#include <QApplication>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QEventLoop>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMutex>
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
#include <QWebEngineHistory>
#include <QWebEngineLoadingInfo>
#include <QWebEngineNewWindowRequest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>
#include <QWindow>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>
#include <QtWebEngineCore/qtwebenginecoreversion.h>
#include <atomic>
#include <climits>
#include <cstring>
#include <vector>

#if defined(Q_OS_DARWIN) && QT_CONFIG(framework)
#include <dlfcn.h>
#endif

#ifdef HTS_BROWSER_LOGIN_TEST
#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <csignal>
#include <sys/types.h>
#endif
#endif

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

/// Cookies may trail their page this long.
const int settleMs = 300;
const int staleDeleteMs = qtBrowserLoginStaleDeleteMs;
/// A locked folder is retried this many times, each delay twice the last.
const int eraseTries = 6;
/// A pump wakes this often to check its condition.
const int pumpSliceMs = 20;
/// How long the quit waits after deleting the login profiles.
const int profileCloseMs = 200;
const int defaultWidth = 900;
const int defaultHeight = 700;
const int32_t noHttpStatus = -1;
const hts_browser_login_id noSession = 0;

/// Open, then Ending once the harvest starts, then Finishing once finish() runs.
enum class State { Open, Ending, Finishing };

struct Profile {
    QString key;
    int32_t mode = HTS_BL_PROFILE_MEMORY;
    QString folder; // KEEP and FRESH only
    int gen = -1; // the browser stores in <folder>/gen-<gen>, and a wipe moves to a new one
    QByteArray name;
    QWebEngineProfile *web = nullptr;
    // Did an earlier process store this generation? Qt never reports its cookies.
    bool earlierRun = false;
    QMap<QString, QNetworkCookie> jar;
    // Qt removals not yet applied to the jar. A second identical removal cancels the first.
    QSet<QString> pendingRemovals;
    bool clearing = false; // a wipe runs, or is posted
};

struct Session {
    hts_browser_login_id id = 0;
    Profile *profile = nullptr;
    QPointer<QWidget> parent;
    QWindow *foreignParent = nullptr; // owned wrapper of a parent that is no Qt widget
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
    bool openDelivered = false;
    bool waitsWipe = false; // opened while its profile had a wipe pending
    bool harvestDeferred = false; // its harvest waits for that wipe
    QPointer<QDialog> window;
    QPointer<QObject> blocker; // the windows the login blocks, recorded at open
    QWebEngineView *view = nullptr;
    QWebEnginePage *page = nullptr;
    QList<QPointer<QWidget>> popups; // the windows its pages opened
    QLineEdit *address = nullptr;
    QLabel *status = nullptr;
    QStringList sites;
    QString finalUrl;
    QString windowSizeText; // "WIDTHxHEIGHT" once known
    QSize wantedView; // the view's size until its first build
    // configure() values as of open()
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
    // open() deletes these leftover folders first, and cookies() answers BUSY.
    QSet<QString> pendingDelete;
    // While forget() drops these, open() and cookies() answer BUSY.
    QSet<QString> forgettingKeys;
    // The highest generation each folder used in this process, so no storage path is used twice.
    QMap<QString, int> lastGen;
    // Inside a callback, pumping calls and configure() answer BUSY.
    int callbackDepth = 0;
    // This counts trace callbacks under an API call, where open() answers BUSY.
    int traceInsideApi = 0;
    // trace() uses this to detect an enclosing API call.
    int apiDepth = 0;
    // Only one pumping call (run, cookies, forget, screenshot) may run at a time.
    bool pumping = false;
    // open() answers BUSY so teardown misses no new session.
    bool quitting = false;
    // The application quit inside a callback or a pumping call, so teardown runs once it returns.
    bool teardownPending = false;
    // One deferred delete is queued at a time.
    bool teardownPosted = false;
    // configure() sets this in the tests.
    std::atomic<int> forceAbsent{0};
    // Qt found its helper process once, and keeps that path.
    std::atomic<bool> runtimeSeen{false};
    // These sessions have a queued close(HARVEST).
    QMutex closeLock;
    QSet<hts_browser_login_id> queuedHarvests;
#ifdef HTS_BROWSER_LOGIN_TEST
    hts_browser_login_trace_fn trace = nullptr;
    void *traceCtx = nullptr;
#endif
    // configure() values
    int32_t width = 0;
    int32_t height = 0;
    QByteArray acceptLanguage;
    QByteArray userAgent;
    QByteArray automation;
    QByteArray donePrefix;
    // Qt runs these dialogs in nested loops, so deletes wait until all return.
    int jsDialogs = 0;
    QList<QPointer<QObject>> doomed;
    // deleteDoomed() erases these folders of dropped profiles once the dialogs return.
    QStringList doomedGens;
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

void postPendingTeardown();
void runPendingTeardown();

template <typename F> void inCallback(F f)
{
    bk().callbackDepth++;
    f();
    bk().callbackDepth--;

    if (bk().callbackDepth == 0 && bk().teardownPending) {
        postPendingTeardown();
    }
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
    const bool insideApi = b.apiDepth > 0;
    b.traceInsideApi += insideApi ? 1 : 0;
    inCallback([&]() {
        b.trace(b.traceCtx, id, event, url.isNull() ? nullptr : u.constData(), status,
                detail.isNull() ? nullptr : d.constData());
    });
    b.traceInsideApi -= insideApi ? 1 : 0;
#else
    (void) id;
    (void) event;
    (void) url;
    (void) status;
    (void) detail;
#endif
}

void traceDetail(hts_browser_login_id id, int32_t event, const QString &detail)
{
    trace(id, event, QString(), 0, detail);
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
        // Chromium does not pass SameSite on to Qt, so Lax and Strict both read as Default.
        k.c.same_site = HTS_BL_SAMESITE_UNKNOWN;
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

QString genFolder(const QString &folder, int gen)
{
    return folder + "/gen-" + QString::number(gen);
}

QList<int> gensOnDisk(const QString &folder)
{
    QList<int> gens;

    for (const QString &e : QDir(folder).entryList(QStringList() << "gen-*", QDir::Dirs | QDir::NoDotAndDotDot)) {
        bool ok = false;
        const int n = e.mid(4).toInt(&ok);

        if (ok && n >= 0) {
            gens.append(n);
        }
    }

    return gens;
}

/// Returns the generation P's folder takes next. REUSE takes the newest one on disk, unless this process used it.
int chooseGen(const Profile *p, bool reuse)
{
    int onDisk = -1;

    for (const int n : gensOnDisk(p->folder)) {
        onDisk = qMax(onDisk, n);
    }

    const int used = bk().lastGen.value(p->folder, -1);
    const int gen = reuse && onDisk > used ? onDisk : qMax(onDisk, used) + 1;
    bk().lastGen.insert(p->folder, gen);
    return gen;
}

#ifdef HTS_BROWSER_LOGIN_TEST
bool (*eraseHook)(const QString &folder) = nullptr;
#endif

/// Does FOLDER no longer exist after one try to delete it? Windows refuses while Chromium holds a file.
bool eraseFolder(const QString &folder)
{
#ifdef HTS_BROWSER_LOGIN_TEST

    if (eraseHook != nullptr && !eraseHook(folder)) {
        return false;
    }

#endif
    QDir d(folder);
    return !d.exists() || (d.removeRecursively() && !d.exists());
}

/// Deletes the old generations of FOLDER. A locked one survives until the next call.
void deleteStaleGens(const QString &folder)
{
    const int current = bk().lastGen.value(folder, -1);

    for (const int n : gensOnDisk(folder)) {
        if (n != current) {
            eraseFolder(genFolder(folder, n));
        }
    }
}

/// Deletes FOLDERS later, and retries the locked ones up to eraseTries runs. The retries end with the event loop.
void eraseLater(const QStringList &folders, int run = 0)
{
    QTimer::singleShot(staleDeleteMs << run, bk().poster, [folders, run]() {
        QStringList locked;

        for (const QString &folder : folders) {
            if (!eraseFolder(folder)) {
                locked << folder;
            }
        }

        if (!locked.isEmpty() && run + 1 < eraseTries) {
            eraseLater(locked, run + 1);
        }
    });
}

/// Deleting this object disconnects the page's handlers.
/// It is a separate object because blockSignals() and disconnect() on the page crash in ~QWebEngineView.
QObject *newHooks(QWebEnginePage *page)
{
    QObject *hooks = new QObject(page);
    hooks->setObjectName(QStringLiteral("BrowserLoginHooks"));
    return hooks;
}

/// Calls F from the event loop, even from the one exec() leaves after the application exits.
void postLater(void (*f)())
{
    // exec() still delivers deferred deletes after the application exits, unlike timers.
    QObject *later = new QObject();
    QObject::connect(later, &QObject::destroyed, later, f);
    later->deleteLater();
}

/// Deletes the doomed objects, oldest first, once no JavaScript dialog runs.
void deleteDoomed()
{
    Backend &b = bk();

    while (b.jsDialogs == 0 && !b.doomed.isEmpty()) {
        delete b.doomed.takeFirst().data();
    }

    if (b.jsDialogs == 0 && !b.doomedGens.isEmpty()) {
        const QStringList gens = b.doomedGens;
        b.doomedGens.clear();
        for (const QString &gen : gens) {
            eraseFolder(gen);
        }

        // Chromium still writes to a deleted profile's folder for a moment.
        eraseLater(gens);
    }
}

/// This page counts its open dialogs.
class LoginPage : public QWebEnginePage
{
    public:
        LoginPage(QWebEngineProfile *profile, QObject *parent) : QWebEnginePage(profile, parent)
        {
            setObjectName(QStringLiteral("BrowserLoginPage"));
        }

        /// Refuses new dialogs, and stops the page once its own dialogs return.
        void doom()
        {
            doomed = true;
            freezeLater();
        }

    protected:
        void javaScriptAlert(const QUrl &origin, const QString &msg) override
        {
            if (doomed) {
                return;
            }

            DialogScope d(this);
            QWebEnginePage::javaScriptAlert(origin, msg);
        }

        bool javaScriptConfirm(const QUrl &origin, const QString &msg) override
        {
            if (doomed) {
                return false;
            }

            DialogScope d(this);
            return QWebEnginePage::javaScriptConfirm(origin, msg);
        }

        bool javaScriptPrompt(const QUrl &origin, const QString &msg, const QString &defaultValue,
                              QString *result) override
        {
            if (doomed) {
                return false;
            }

            DialogScope d(this);
            return QWebEnginePage::javaScriptPrompt(origin, msg, defaultValue, result);
        }

        QStringList chooseFiles(FileSelectionMode mode, const QStringList &oldFiles,
                                const QStringList &acceptedMimeTypes) override
        {
            if (doomed) {
                return QStringList();
            }

            DialogScope d(this);
            return QWebEnginePage::chooseFiles(mode, oldFiles, acceptedMimeTypes);
        }

    private:
        /// Counts one open dialog.
        struct DialogScope {
            // A host may delete the page's parent outright.
            QPointer<LoginPage> page;

            explicit DialogScope(LoginPage *p) : page(p)
            {
                page->dialogs++;
                bk().jsDialogs++;
            }

            ~DialogScope()
            {
                Backend &b = bk();

                if (!page.isNull()) {
                    page->dialogs--;

                    if (page->doomed) {
                        page->freezeLater();
                    }
                }

                if (--b.jsDialogs > 0) {
                    return;
                }

                // This dialog's page may be doomed, so delete later.
                if (!b.doomed.isEmpty()) {
                    postLater(deleteDoomed);
                }

                if (b.teardownPending) {
                    postPendingTeardown();
                }
            }
        };

        /// Freezes the page from the event loop, as its own dialog may still be on the stack.
        void freezeLater()
        {
            QTimer::singleShot(0, this, [this]() {
                if (dialogs == 0 && lifecycleState() == LifecycleState::Active) {
                    triggerAction(Stop);
                    setLifecycleState(LifecycleState::Frozen);
                }
            });
        }

        bool doomed = false;
        int dialogs = 0;
};

/// Deletes O, but only hides and silences it while a dialog runs.
void deleteWhenSafe(QObject *o)
{
    if (o == nullptr) {
        return;
    }

    Backend &b = bk();

    if (b.jsDialogs == 0) {
        // A profile must outlive its pages, and O may be a child of a doomed object.
        QPointer<QObject> alive(o);
        deleteDoomed();
        delete alive.data();
        return;
    }

    qDeleteAll(o->findChildren<QObject *>(QStringLiteral("BrowserLoginHooks")));
    QList<QWebEnginePage *> pages = o->findChildren<QWebEnginePage *>(QStringLiteral("BrowserLoginPage"));

    if (o->objectName() == QStringLiteral("BrowserLoginPage")) {
        pages.append(static_cast<QWebEnginePage *>(o));
    }

    // This also ends the dialogs, and covers popups, which stay visible when their parent hides.
    for (QWidget *w : o->findChildren<QWidget *>()) {
        if (w->isWindow()) {
            w->hide();
        }
    }

    if (o->isWidgetType()) {
        static_cast<QWidget *>(o)->hide();
    }

    // Only LoginPage objects carry that name.
    for (QWebEnginePage *page : pages) {
        static_cast<LoginPage *>(page)->doom();
    }

    b.doomed.append(o);
}

void makeWeb(Profile *p, hts_browser_login_id traceId)
{
    if (p->mode == HTS_BL_PROFILE_MEMORY) {
        // A profile with no storage name is off the record: nothing reaches the disk.
        p->web = new QWebEngineProfile();
    } else {
        // Recreating a disk profile at a path used before makes Qt read freed memory.
        if (p->gen < 0) {
            p->gen = chooseGen(p, /*reuse=*/true);
            p->earlierRun = gensOnDisk(p->folder).contains(p->gen);
        }

        const QString path = genFolder(p->folder, p->gen);
        // Made now, so a restart after a wipe never takes the older generation back.
        QDir().mkpath(path);
        deleteStaleGens(p->folder);
        const QByteArray hash = QCryptographicHash::hash(path.toUtf8(), QCryptographicHash::Sha1).toHex();
        p->web = new QWebEngineProfile("login-" + QString::fromLatin1(hash));
        p->web->setPersistentStoragePath(path);
        p->web->setCachePath(path + "/cache");
    }

    Backend &b = bk();
    b.runtimeSeen = true;

    if (!b.userAgent.isEmpty()) {
        p->web->setHttpUserAgent(QString::fromUtf8(b.userAgent));
    }

    if (!b.acceptLanguage.isEmpty()) {
        p->web->setHttpAcceptLanguage(QString::fromUtf8(b.acceptLanguage));
    }

    QWebEngineCookieStore *store = p->web->cookieStore();
    QObject::connect(store, &QWebEngineCookieStore::cookieAdded, p->web, [p](const QNetworkCookie & c) {
        p->jar.insert(cookieKey(c), c);
        p->pendingRemovals.remove(cookieKey(c));

        for (Session *s : sessionsOn(p)) {
            traceDetail(s->id, HTS_BL_EV_COOKIE, QString::fromUtf8(c.name()));
        }
    });
    QObject::connect(store, &QWebEngineCookieStore::cookieRemoved, p->web, [p](const QNetworkCookie & c) {
        const QString key = cookieKey(c);

        if (!p->pendingRemovals.remove(key)) {
            p->pendingRemovals.insert(key);
        }
    });

    if (p->mode != HTS_BL_PROFILE_MEMORY) {
        store->loadAllCookies();
    }

    traceDetail(traceId, HTS_BL_EV_PROFILE_CREATED, QString::fromUtf8(p->name));
}

/// If a dialog keeps P's profile alive, queues P's folder for erasing after the dialogs.
void eraseGenAfterDialogs(const Profile *p)
{
    if (p->mode != HTS_BL_PROFILE_MEMORY && p->web != nullptr && bk().jsDialogs > 0) {
        bk().doomedGens.append(genFolder(p->folder, p->gen));
    }
}

/// Deletes the profile's browser side. Every page on it must be gone.
void dropWeb(Profile *p, hts_browser_login_id traceId)
{
    if (p->web != nullptr) {
        // Its handlers use P, which may be freed first.
        p->web->cookieStore()->disconnect(p->web);
    }

    deleteWhenSafe(p->web);
    p->web = nullptr;
    p->jar.clear();
    p->pendingRemovals.clear();
    traceDetail(traceId, HTS_BL_EV_PROFILE_DESTROYED, QString::fromUtf8(p->name));
}

/// This applies P's pending removals first, and drops expired cookies.
QList<QNetworkCookie> jarOf(Profile *p)
{
    for (const QString &key : p->pendingRemovals) {
        p->jar.remove(key);
    }

    p->pendingRemovals.clear();
    // Chromium reports no removal when a cookie expires.
    const qint64 now = QDateTime::currentSecsSinceEpoch();

    for (auto it = p->jar.begin(); it != p->jar.end();) {
        if (!it->isSessionCookie() && it->expirationDate().toSecsSinceEpoch() <= now) {
            it = p->jar.erase(it);
        } else {
            ++it;
        }
    }

    return p->jar.values();
}

void deliverOpen(Session *s)
{
    if (s->openDelivered) {
        return;
    }

    s->openDelivered = true;

    if (s->onOpen != nullptr) {
        inCallback([s]() {
            s->onOpen(s->ctx, s->id);
        });
    }
}

void info(Session *s, const char *key, const QString &value)
{
    if (s->onInfo != nullptr) {
        const QByteArray v = value.toUtf8();
        inCallback([s, key, &v]() {
            s->onInfo(s->ctx, key, v.constData());
        });
    }
}

/// Shows TEXT under the page, and the window absorbs any height change so the page keeps its size.
void setStatus(Session *s, const QString &text)
{
    // A maximized or full-screen window keeps its size.
    const bool fixed = (s->window->windowState() & (Qt::WindowMaximized | Qt::WindowFullScreen)) != 0;
    const QSize before = s->view == nullptr || fixed ? QSize() : s->view->size();
    s->status->setText(text);

    if (before.isValid()) {
        s->window->layout()->activate();
        s->window->resize(s->window->size() + before - s->view->size());
    }
}

void buildPage(Session *s, const QUrl &url);
void openPopup(hts_browser_login_id id, QWebEngineNewWindowRequest &r);

/// Is U blank, as a popup that gets its address later starts?
bool blankUrl(const QUrl &u)
{
    return u.isEmpty() || u == QUrl(QStringLiteral("about:blank"));
}

/// Deletes the popup windows of S, and their pages with them.
void deletePopups(Session *s)
{
    for (const QPointer<QWidget> &w : s->popups) {
        deleteWhenSafe(w.data());
    }

    s->popups.clear();
}

/// Makes U the final URL of S, if S is open and U is a web address.
void noteUrl(Session *s, const QUrl &u)
{
    if (s->state == State::Open && !siteOf(u).isEmpty()) {
        s->finalUrl = u.toString(QUrl::FullyEncoded);
    }
}

/// Notes the view's size for the end sequence.
void noteView(Session *s)
{
    if (s->view != nullptr) {
        s->windowSizeText = QString("%1x%2").arg(s->view->width()).arg(s->view->height());
    }
}

/// Ends S with RESULT: runs its end sequence, then deletes it.
void finish(Session *s, int32_t result)
{
    if (s->state == State::Finishing) {
        return;
    }

    Backend &b = bk();
    const hts_browser_login_id id = s->id;
    s->state = State::Finishing;
    deliverOpen(s);

    // on_open may have destroyed the parent, and the window with it.
    noteView(s);
    const QString userAgent = s->profile->web->httpUserAgent();

    const bool harvested = result == HTS_BL_RESULT_DONE_BUTTON || result == HTS_BL_RESULT_DONE_WINDOW
                           || result == HTS_BL_RESULT_DONE_HOST;
    const std::vector<CookieCopy> cookies = copyCookies(harvested ? jarOf(s->profile) : QList<QNetworkCookie>());

    deleteWhenSafe(s->window.data());
    delete s->foreignParent;
    s->foreignParent = nullptr;
    trace(id, HTS_BL_EV_CLOSE, /*url=*/QString(), /*status=*/result);

    if (s->onPage != nullptr) {
        for (const QString &site : s->sites) {
            const QByteArray u = site.toUtf8();
            int32_t more = 0;
            inCallback([s, &u, &more]() {
                more = s->onPage(s->ctx, u.constData());
            });

            if (more == 0) {
                break;
            }
        }
    }

    info(s, "user-agent", userAgent);

    // With no page, report the start address.
    if (s->finalUrl.isEmpty()) {
        s->finalUrl = s->start.toString(QUrl::FullyEncoded);
    }

    info(s, "final-url", s->finalUrl);

    // The size is unknown if the window died early.
    if (!s->windowSizeText.isEmpty()) {
        info(s, "window-size", s->windowSizeText);
    }

    if (s->onCookie != nullptr) {
        for (const CookieCopy &k : cookies) {
            int32_t more = 0;
            inCallback([s, &k, &more]() {
                more = s->onCookie(s->ctx, &k.c);
            });

            if (more == 0) {
                break;
            }
        }
    }

    // From here on, its id answers NO_SESSION.
    b.sessions.remove(id);
    inCallback([s, result]() {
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

/// Ends session ID, if still there, with the result it holds.
void finishLater(hts_browser_login_id id)
{
    if (Session *s = findSession(id)) {
        finish(s, s->result);
    }
}

/// Ends an open login as BROWSER_GONE, but a pending harvest keeps its result.
void endBrowserGone(Session *s)
{
    if (s->state == State::Open) {
        const hts_browser_login_id id = s->id;
        s->state = State::Ending;
        s->result = HTS_BL_RESULT_BROWSER_GONE;
        QTimer::singleShot(0, bk().poster, [id]() {
            finishLater(id);
        });
    }
}

#ifdef HTS_BROWSER_LOGIN_TEST
bool settleHeld = false;
#endif

/// Ends session ID once the cookies had time to settle.
void finishAfterSettle(hts_browser_login_id id, int ms)
{
    QTimer::singleShot(ms, bk().poster, [id]() {
#ifdef HTS_BROWSER_LOGIN_TEST

        if (settleHeld) {
            finishAfterSettle(id, pumpSliceMs);
            return;
        }

#endif
        finishLater(id);
    });
}

// macOS shows a window-modal window as a sheet, so it blocks with the event filters for the whole login.
#ifdef Q_OS_MACOS
bool blockByFilter = true;
#else
bool blockByFilter = false;
#endif

/// Blocks the input of S's parent until S's window is destroyed, without disabling it. Window modality blocks it
/// while the window is shown, and hiding lifts that, so the event filters take over AT_HIDE, for the windows blocked
/// at open.
void blockParent(Session *s, bool atHide)
{
    if (atHide) {
        if (!s->blocker.isNull() && s->window->windowModality() == Qt::WindowModal) {
            startParentBlock(s->blocker);
        }

        return;
    }

    if (s->parent == nullptr || s->parent->window()->windowHandle() == nullptr) {
        return;
    }

    s->blocker = recordParentBlock(s->parent->window(), s->window);

    if (blockByFilter) {
        startParentBlock(s->blocker);
    } else {
        s->window->setWindowModality(Qt::WindowModal);
    }
}

/// Starts the harvest of S, which ends it with RESULT once the last cookies had time to arrive.
void harvest(Session *s, int32_t result)
{
    if (s->state != State::Open) {
        return;
    }

    // A session must never harvest cookies a pending wipe will delete.
    if (s->waitsWipe && s->profile->clearing) {
        s->harvestDeferred = true;
        const hts_browser_login_id id = s->id;
        QTimer::singleShot(settleMs, bk().poster, [id, result]() {
            if (Session *t = findSession(id)) {
                harvest(t, result);
            }
        });
        return;
    }

    s->state = State::Ending;
    s->result = result;

    // The parent may destroy the window early.
    noteView(s);

    // A hidden login window does not hide its popups.
    deletePopups(s);

    if (!s->window.isNull()) {
        blockParent(s, true);
        s->window->hide();
    }

    finishAfterSettle(s->id, settleMs);
}

void discard(Session *s)
{
    if (s->state == State::Open) {
        finish(s, HTS_BL_RESULT_DISCARDED);
    }
}

/// Deletes P's pages and login data, then reloads windows signed out.
void wipe(Profile *p, hts_browser_login_id traceId)
{
    p->clearing = true;
    QMap<hts_browser_login_id, QUrl> reload;

    for (Session *s : sessionsOn(p)) {
        if (s->page == nullptr) {
            continue;
        }

        const QUrl url = s->view->url().isEmpty() ? loginTypedUrl(s->address->text()) : s->view->url();

        if (s->state == State::Open) {
            reload.insert(s->id, url);
            // The wipe deletes those sites' cookies.
            s->sites.clear();
        }

        deletePopups(s);
        deleteWhenSafe(s->view);
        s->view = nullptr;
        deleteWhenSafe(s->page);
        s->page = nullptr;
    }

    eraseGenAfterDialogs(p);
    dropWeb(p, traceId);

    if (p->mode != HTS_BL_PROFILE_MEMORY) {
        // A new generation folder starts empty, web storage included.
        QStringList stale;

        for (const int n : gensOnDisk(p->folder)) {
            stale << genFolder(p->folder, n);
        }

        p->gen = chooseGen(p, /*reuse=*/false);
        p->earlierRun = false;
        eraseLater(stale);
    }

    makeWeb(p, traceId);
    p->clearing = false;

    // This includes windows opened during the wipe.
    for (Session *s : sessionsOn(p)) {
        if (s->state == State::Open && !s->window.isNull() && s->page == nullptr) {
            buildPage(s, reload.value(s->id, s->start));
        }
    }
}

/// Posts P's wipe, as the callback may run in a doomed page's signal.
void postWipe(Profile *p, hts_browser_login_id traceId, int delayMs = 0)
{
    p->clearing = true;
    const QString key = p->key;
    QTimer::singleShot(delayMs, bk().poster, [key, traceId]() {
        Profile *q = bk().profiles.value(key, nullptr);

        if (q == nullptr || !q->clearing) {
            return;
        }

        // A Done click queued before this wipe harvests first.
        for (Session *s : sessionsOn(q)) {
            if (s->state != State::Open) {
                postWipe(q, traceId, settleMs);
                return;
            }
        }

        wipe(q, traceId);
    });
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

    const QString key = p->key;
    p->clearing = true;
    deliverOpen(s);
    trace(id, HTS_BL_EV_CLEAR);
    // Re-fetch: a host that breaks the no-nested-loop rule may end the session here.
    s = findSession(id);
    p = bk().profiles.value(key, nullptr);

    if (s != nullptr && p != nullptr && s->onClear != nullptr) {
        const std::vector<CookieCopy> cookies = copyCookies(jarOf(p));
        std::vector<const hts_browser_login_cookie *> ptrs;

        for (const CookieCopy &k : cookies) {
            ptrs.push_back(&k.c);
        }

        inCallback([s, &ptrs]() {
            s->onClear(s->ctx, s->id, ptrs.data(), ptrs.size());
        });
    }

    if (Profile *q = bk().profiles.value(key, nullptr)) {
        wipe(q, id);
    }
}

class LoginWindow : public QDialog
{
    public:
        LoginWindow(hts_browser_login_id id, QWidget *parent) : QDialog(parent, Qt::Window), sid(id)
        {
            setObjectName(QStringLiteral("BrowserLoginWindow"));
        }

        // As in WinHTTrack, Escape does not end the login.
        void reject() override
        {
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

/// Does U, as shown or fully encoded, start with PREFIX?
bool underPrefix(const QUrl &u, const QByteArray &prefix)
{
    return u.toString().toUtf8().startsWith(prefix) || u.toString(QUrl::FullyEncoded).toUtf8().startsWith(prefix);
}

/// Posts on_info, so no host callback runs inside a page signal.
void postInfo(hts_browser_login_id id, const char *key, const QString &value)
{
    QTimer::singleShot(0, bk().poster, [id, key, value]() {
        Session *t = findSession(id);

        if (t != nullptr && t->state == State::Open) {
            deliverOpen(t);
            t = findSession(id);
        }

        if (t != nullptr && t->state == State::Open) {
            info(t, key, value);
        }
    });
}

/// Sets S's foreign parent again, which Qt drops whenever it recreates the login window's native window.
void keepForeignParent(Session *s)
{
    QWindow *handle = s->window.isNull() ? nullptr : s->window->windowHandle();

    if (s->foreignParent != nullptr && handle != nullptr && handle->transientParent() != s->foreignParent) {
        handle->setTransientParent(s->foreignParent);
    }
}

void buildPage(Session *s, const QUrl &url)
{
    const hts_browser_login_id id = s->id;
    const QPointer<QWindow> handle = s->window->isVisible() ? s->window->windowHandle() : nullptr;
    const WId native = handle.isNull() ? 0 : handle->winId();
    s->page = new LoginPage(s->profile->web, s->window);
    // The view is made after the buttons, so Tab reaches it last, as in WinHTTrack.
    s->view = new QWebEngineView(s->window);
    s->view->setPage(s->page);
    QObject *hooks = newHooks(s->page);
    // Below the address bar and the message.
    static_cast<QVBoxLayout *>(s->window->layout())->insertWidget(2, s->view, 1);
    s->view->setFocus();

    // The requested size is the view's, so the window grows by the bars around it.
    if (s->wantedView.isValid()) {
        s->window->layout()->activate();
        s->window->resize(s->window->size() + s->wantedView - s->view->size());
        s->wantedView = QSize();
    }

    QObject::connect(s->view, &QWebEngineView::urlChanged, hooks, [id](const QUrl & u) {
        Session *t = findSession(id);

        if (t == nullptr || t->state != State::Open) {
            return;
        }

        t->address->setText(u.toString());

        // A pending load is not in the history yet.
        if (t->page != nullptr && u == t->page->history()->currentItem().url()) {
            noteUrl(t, u);
        }

        if (!t->donePrefix.isEmpty() && underPrefix(u, t->donePrefix)) {
            harvest(t, HTS_BL_RESULT_DONE_BUTTON);
        }
    });
    QObject::connect(s->page, &QWebEnginePage::loadingChanged, hooks, [id](const QWebEngineLoadingInfo & li) {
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

        // A site counts once it answered, even with an HTTP error.
        if (li.status() == QWebEngineLoadingInfo::LoadSucceededStatus || http) {
            addSite(t, li.url());
        }

        trace(id, HTS_BL_EV_NAV_DONE, li.url().toString(), http ? li.errorCode() : noHttpStatus);

        // WebView2 commits an error page at the failed URL, so WinHTTrack reports it.
        if (li.status() == QWebEngineLoadingInfo::LoadFailedStatus) {
            noteUrl(t, li.url());
        } else if (t->page != nullptr) {
            noteUrl(t, t->page->history()->currentItem().url());
        }

        if (li.status() == QWebEngineLoadingInfo::LoadSucceededStatus && !t->automation.isEmpty() && t->page != nullptr) {
            t->page->runJavaScript(QString::fromUtf8(t->automation));
        }
    });
    QObject::connect(s->page, &QWebEnginePage::certificateError, hooks, [id](const QWebEngineCertificateError & e) {
        Session *t = findSession(id);

        if (t == nullptr || t->state != State::Open) {
            return;
        }

        // Left unanswered, the error is refused, so the browser shows its own error page.
        setStatus(t, t->texts.at(HTS_BL_TEXT_TLS_ERROR) + " " + e.url().host() + ": " + e.description());
        postInfo(id, "tls-error", e.url().host() + " " + e.description());
    });
    QObject::connect(s->page, &QWebEnginePage::renderProcessTerminated, hooks,
    [id](QWebEnginePage::RenderProcessTerminationStatus st, int) {
        Session *t = findSession(id);

        if (t == nullptr || t->state != State::Open || st == QWebEnginePage::NormalTerminationStatus) {
            return;
        }

        setStatus(t, t->texts.at(HTS_BL_TEXT_CRASH));
        postInfo(id, "renderer-crash", QString());
        trace(id, HTS_BL_EV_RENDERER_CRASH, QString(), static_cast<int32_t>(st));
    });
    QObject::connect(s->page, &QWebEnginePage::newWindowRequested, hooks, [id](QWebEngineNewWindowRequest & r) {
        openPopup(id, r);
    });

    if (url.isEmpty()) {
        s->view->setUrl(QUrl(QStringLiteral("about:blank")));
    } else {
        s->view->load(url);
    }

    // The first view of a shown window recreates its native window for OpenGL, and Qt 6.4 then drops it from its modal
    // windows. Showing it again puts it on top of the modal windows opened since.
    const bool recreated = native != 0
                           && (handle.isNull() || s->window->windowHandle() != handle || handle->winId() != native);

    if (recreated && s->window->windowModality() == Qt::WindowModal) {
        s->window->hide();
        s->window->show();
    }

    keepForeignParent(s);
}

/// Opens R's popup on the profile of session ID. openIn() keeps window.opener.
/// Only a web page or a blank one may open, and the window shows once a web page loads in it.
void openPopup(hts_browser_login_id id, QWebEngineNewWindowRequest &r)
{
    Session *s = findSession(id);
    const QUrl url = r.requestedUrl();

    if (s == nullptr || s->state != State::Open || s->profile->clearing || (!isWebUrl(url) && !blankUrl(url))) {
        return;
    }

    QWidget *win = new QWidget(s->window, Qt::Window);
    win->setObjectName(QStringLiteral("BrowserLoginPopup"));
    win->setAttribute(Qt::WA_DeleteOnClose);
    QWebEngineView *view = new QWebEngineView(win);
    QWebEnginePage *page = new LoginPage(s->profile->web, view);
    view->setPage(page);
    QObject *hooks = newHooks(page);
    QVBoxLayout *layout = new QVBoxLayout(win);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(view);
    const QRect asked = r.requestedGeometry();
    win->resize(asked.width() > 0 && asked.height() > 0 ? asked.size() : QSize(500, 600));
    s->popups.removeAll(QPointer<QWidget>());
    s->popups.append(win);

    // Posted, so the page is not deleted inside its own signal.
    QObject::connect(page, &QWebEnginePage::windowCloseRequested, hooks, [id, win]() {
        QTimer::singleShot(0, bk().poster, [id, w = QPointer<QWidget>(win)]() {
            if (Session *t = findSession(id)) {
                // A sign-in popup may post its answer and close before its load ends, so its committed page counts here.
                if (QWebEngineView *v = w.isNull() ? nullptr : w->findChild<QWebEngineView *>()) {
                    addSite(t, v->history()->currentItem().url());
                }

                t->popups.removeAll(w);
            }

            deleteWhenSafe(w.data());
        });
    });
    QObject::connect(page, &QWebEnginePage::titleChanged, win, &QWidget::setWindowTitle);
    QObject::connect(page, &QWebEnginePage::newWindowRequested, hooks, [id](QWebEngineNewWindowRequest & next) {
        openPopup(id, next);
    });
    QObject::connect(page, &QWebEnginePage::loadingChanged, hooks, [id, win](const QWebEngineLoadingInfo & li) {
        Session *t = findSession(id);

        // A sign-in popup often opens blank and gets its address later. A javascript: popup stays hidden.
        if (li.status() == QWebEngineLoadingInfo::LoadStartedStatus && isWebUrl(li.url()) && !win->isVisible()) {
            win->show();
        }

        // As for the login page, a site counts once it answered.
        if (t != nullptr && (li.status() == QWebEngineLoadingInfo::LoadSucceededStatus
                             || li.errorDomain() == QWebEngineLoadingInfo::HttpStatusCodeDomain)) {
            addSite(t, li.url());
        }
    });

    r.openIn(page);
}

void buildWindow(Session *s, int w, int h)
{
    const hts_browser_login_id id = s->id;
    LoginWindow *win = new LoginWindow(id, s->parent);
    s->window = win;

    // The parent deletes its children next, but a running JavaScript dialog still needs the window.
    if (!s->parent.isNull()) {
        QObject::connect(s->parent, &QObject::destroyed, win, [win, id]() {
            if (bk().jsDialogs > 0) {
                win->setParent(nullptr, win->windowFlags());
                deleteWhenSafe(win);

                if (Session *t = findSession(id)) {
                    endBrowserGone(t);
                }
            }
        });
    }

    if (s->foreignParent != nullptr) {
        win->winId();
        win->windowHandle()->setTransientParent(s->foreignParent);
    }

    // setEnabled(false) would also disable a dialog the host opens during the login.
    blockParent(s, false);

    win->setWindowTitle(s->texts.at(HTS_BL_TEXT_TITLE));
    win->resize(w, h);
    s->wantedView = QSize(w, h);

    s->address = new QLineEdit(s->start.toString(), win);
    QPushButton *go = new QPushButton(s->texts.at(HTS_BL_TEXT_GO), win);
    QPushButton *clear = new QPushButton(s->texts.at(HTS_BL_TEXT_CLEAR), win);
    QLabel *message = new QLabel(s->texts.at(HTS_BL_TEXT_MESSAGE), win);
    message->setWordWrap(true);
    message->setVisible(!message->text().isEmpty());
    s->status = new QLabel(win);
    s->status->setWordWrap(true);
    QPushButton *done = new QPushButton(s->texts.at(HTS_BL_TEXT_DONE), win);
    QPushButton *help = new QPushButton(s->texts.at(HTS_BL_TEXT_HELP), win); // Help goes last, as in the wizard
    help->setVisible(s->onHelp != nullptr);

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
    buttons->addWidget(done, 1);
    buttons->addWidget(help);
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
            deliverOpen(t);
            t = findSession(id);

            if (t != nullptr) {
                inCallback([t]() {
                    t->onHelp(t->ctx, t->id);
                });
            }
        }
    });
    QObject::connect(done, &QPushButton::clicked, win, [id]() {
        if (Session *t = findSession(id)) {
            harvest(t, HTS_BL_RESULT_DONE_BUTTON);
        }
    });
    // The parent takes the window with it, but a harvest keeps its result.
    QObject::connect(win, &QObject::destroyed, bk().poster, [id]() {
        Session *t = findSession(id);

        if (t == nullptr) {
            return;
        }

        t->view = nullptr;
        t->page = nullptr;
        t->address = nullptr;
        t->status = nullptr;
        endBrowserGone(t);
    });

    // A posted wipe builds the page once the profile is empty.
    if (!s->profile->clearing) {
        buildPage(s, s->start);
    }

    win->show();
    keepForeignParent(s);
}

bool validMode(int32_t mode)
{
    return mode == HTS_BL_PROFILE_KEEP || mode == HTS_BL_PROFILE_FRESH || mode == HTS_BL_PROFILE_MEMORY;
}

/// The folder a KEEP or FRESH profile named NAME uses.
QString folderOf(const char *name)
{
    const QString path = name != nullptr && *name != '\0'
                         ? QDir::cleanPath(QDir(QString::fromUtf8(name)).absolutePath())
                         : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/browser-login";
    // Two names of one folder, such as a symlink, must share one profile, so resolve the part that exists.
    QString tail;
    QFileInfo at(path);

    while (!at.exists() && at.absolutePath() != at.absoluteFilePath()) {
        tail = "/" + at.fileName() + tail;
        at = QFileInfo(at.absolutePath());
    }

    // A root has no other name, so it stays as written.
    const QString real = at.isRoot() ? QString() : at.canonicalFilePath();
    return real.isEmpty() ? path : QDir::cleanPath(real + tail);
}

/// NULL and "" name the same default profile.
QString keyOf(const char *name, int32_t mode)
{
    if (mode == HTS_BL_PROFILE_MEMORY) {
        return "memory:" + QString::fromUtf8(name == nullptr ? "" : name);
    }

    return "disk:" + folderOf(name);
}

Profile *newProfile(const QString &key, const char *name, int32_t mode)
{
    Profile *p = new Profile;
    p->key = key;
    // FRESH is KEEP once open() emptied the folder.
    p->mode = mode == HTS_BL_PROFILE_MEMORY ? HTS_BL_PROFILE_MEMORY : HTS_BL_PROFILE_KEEP;
    p->name = name == nullptr ? QByteArray() : QByteArray(name);

    if (p->mode != HTS_BL_PROFILE_MEMORY) {
        p->folder = folderOf(name);
    }

    return p;
}

/// Deletes P once no session and no cookies() read uses it.
void dropProfile(Profile *p, hts_browser_login_id traceId)
{
    dropWeb(p, traceId);
    bk().profiles.remove(p->key);
    delete p;
}

/// Pumps the event loop until DONE holds, for at most MS. Did DONE hold?
template <typename F> bool pump(int ms, F done)
{
    QDeadlineTimer deadline(ms);

    while (!done()) {
        if (deadline.hasExpired()) {
            return false;
        }

        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, pumpSliceMs);
    }

    return true;
}

const char *const englishTexts[] = {
    "Log in", "Go", "Done", "Clear login", "Help", "Certificate error:", "The page crashed. Done still keeps the login.",
    ""
};

/// Does Qt's helper process exist where Qt looks for it?
bool helperFound()
{
    // Without an application the app folder is unknown, so answer on the safe side.
    if (QCoreApplication::instance() == nullptr) {
        return true;
    }

#if QTWEBENGINECORE_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    const QString name = QString::fromLatin1(qWebEngineProcessName());
#else
    const QString name = QStringLiteral("QtWebEngineProcess");
#endif
#ifdef Q_OS_WIN
    QStringList binaries{name + ".exe"};
#if QTWEBENGINECORE_VERSION < QT_VERSION_CHECK(6, 5, 0)
    // A Qt 6.4 debug build names its helper with the debug postfix.
    binaries << name + "d.exe";
#endif
#else
    const QStringList binaries{name};
#endif
    // The search of subProcessPath() in Qt's web_engine_library_info.cpp.
    QStringList candidates;
    const QString fromEnv = qEnvironmentVariable("QTWEBENGINEPROCESS_PATH");

    if (!fromEnv.isEmpty()) {
        candidates << fromEnv;
    } else {
#if defined(Q_OS_DARWIN) && QT_CONFIG(framework)
        Dl_info dl;

        if (dladdr(reinterpret_cast<const void *>(&qWebEngineChromiumVersion), &dl) == 0 || dl.dli_fname == nullptr) {
            return true;
        }

        const QString lib = QFile::decodeName(dl.dli_fname);
        const qsizetype end = lib.lastIndexOf("QtWebEngineCore.framework/");

        if (end < 0) {
            return true;
        }

        candidates << lib.left(end) + "QtWebEngineCore.framework/Helpers/" + name + ".app/Contents/MacOS/" + name;
#endif

        for (const QString &binary : binaries) {
#if !(defined(Q_OS_DARWIN) && QT_CONFIG(framework))
            candidates << QLibraryInfo::path(QLibraryInfo::LibraryExecutablesPath) + "/" + binary;
            candidates << QLibraryInfo::path(QLibraryInfo::BinariesPath) + "/" + binary;
#endif
            candidates << QCoreApplication::applicationDirPath() + "/" + binary;
        }
    }

    for (const QString &c : candidates) {
        if (QFileInfo::exists(c)) {
            return true;
        }
    }

    return false;
}

/// Is the runtime missing, or forced absent? Without its helper, Qt aborts the process.
bool runtimeAbsent()
{
    const Backend &b = bk();
    return b.forceAbsent.load() != 0 || (!b.runtimeSeen.load() && !helperFound());
}

int32_t HTS_BL_CALL blAvailable(char *version, size_t versionSize)
{
    if (version != nullptr && versionSize > 0) {
        const char *v = qWebEngineChromiumVersion();
        const size_t n = qMin(std::strlen(v), versionSize - 1);
        std::memcpy(version, v, n);
        version[n] = '\0';
    }

    return runtimeAbsent() ? 0 : 1;
}

/// Closes each open popup once, and at most eight, because one that ignores close() or opens another would loop.
void closeMenuPopups()
{
    QList<QPointer<QWidget>> closed;

    while (QWidget *popup = QApplication::activePopupWidget()) {
        if (closed.contains(popup) || closed.size() >= 8) {
            break;
        }

        closed.append(popup);
        popup->close();
    }
}

hts_browser_login_id HTS_BL_CALL blOpen(const hts_browser_login_request *request, int32_t *result)
{
    int32_t dummy = 0;
    int32_t &res = result != nullptr ? *result : dummy;
    Backend &b = bk();

    if (!onGuiThread() || b.traceInsideApi > 0 || b.poster == nullptr || b.quitting) {
        res = HTS_BL_RESULT_BUSY;
        return 0;
    }

    if (request == nullptr || request->size < HTS_BL_REQUEST_SIZE_1 || request->on_finished == nullptr
            || !validMode(request->profile_mode) || (request->text_count > 0 && request->texts == nullptr)
            || request->width < 0 || request->height < 0) {
        res = HTS_BL_RESULT_BAD_REQUEST;
        return 0;
    }

    // Showing the window closes popups, whose handlers may delete the parent, so close them first.
    const QPointer<QWidget> watchedParent = request->parent == nullptr
                                            ? nullptr : QWidget::find(reinterpret_cast<WId>(request->parent));
    const bool qtParent = !watchedParent.isNull();
    closeMenuPopups();

    if (qtParent && watchedParent.isNull()) {
        res = HTS_BL_RESULT_BAD_REQUEST;
        return 0;
    }

    // show() would close a surviving popup again, with the session half built.
    if (QApplication::activePopupWidget() != nullptr) {
        res = HTS_BL_RESULT_BUSY;
        return 0;
    }

    if (runtimeAbsent()) {
        res = HTS_BL_RESULT_NO_RUNTIME;
        return 0;
    }

    const QString key = keyOf(request->profile, request->profile_mode);
    Profile *p = b.profiles.value(key, nullptr);
    const bool fresh = request->profile_mode == HTS_BL_PROFILE_FRESH;

    if (b.forgettingKeys.contains(key)) {
        res = HTS_BL_RESULT_BUSY;
        return 0;
    }

    // A FRESH wipe would empty a pending harvest's cookies, and a queued or deferred close(HARVEST) counts as pending.
    if (p != nullptr && fresh) {
        QMutexLocker lock(&b.closeLock);

        for (Session *o : sessionsOn(p)) {
            if (o->state != State::Open || o->harvestDeferred || b.queuedHarvests.contains(o->id)) {
                res = HTS_BL_RESULT_BUSY;
                return 0;
            }
        }
    }

    const bool newOne = p == nullptr;

    if (newOne) {
        p = newProfile(key, request->profile, request->profile_mode);

        if (p->mode != HTS_BL_PROFILE_MEMORY) {
            // A folder a forget() left behind holds a login, and FRESH starts empty.
            const bool mustGo = b.pendingDelete.contains(p->folder) || fresh;

            if (mustGo && !eraseFolder(p->folder)) {
                delete p;
                res = HTS_BL_RESULT_BUSY;
                return 0;
            }

            b.pendingDelete.remove(p->folder);
        }
    }

    const hts_browser_login_id id = b.nextId++;
    b.apiDepth++;

    if (newOne) {
        b.profiles.insert(key, p);
        makeWeb(p, id);
    } else if (fresh && !p->clearing) {
        if (b.callbackDepth > 0) {
            postWipe(p, id);
        } else {
            wipe(p, id);
        }
    }

    Session *s = new Session;
    s->id = id;
    s->profile = p;
    s->waitsWipe = p->clearing;

    if (qtParent) {
        s->parent = watchedParent;
    } else if (request->parent != nullptr) {
        s->foreignParent = QWindow::fromWinId(reinterpret_cast<WId>(request->parent));
    }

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

    const int w = b.width > 0 ? b.width : request->width > 0 ? request->width : defaultWidth;
    const int h = b.height > 0 ? b.height : request->height > 0 ? request->height : defaultHeight;
    buildWindow(s, w, h);
    trace(id, HTS_BL_EV_OPEN, s->start.toString());
    b.apiDepth--;

    // on_open comes at the first pump, never inside open().
    QTimer::singleShot(0, b.poster, [id]() {
        if (Session *t = findSession(id)) {
            deliverOpen(t);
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
    deliverOpen(s);

    while (finished == HTS_BL_RESULT_NONE) {
        // After the application exits, exec() returns -1 at once and would spin.
        if (loop.exec() != 0) {
            if (Session *t = findSession(id)) {
                finish(t, t->state == State::Open ? HTS_BL_RESULT_DISCARDED : t->result);
            }
        }
    }

    b.pumping = false;
    runPendingTeardown();
    return finished;
}

void HTS_BL_CALL blClose(hts_browser_login_id id, int32_t mode)
{
    QObject *poster = bk().poster;

    if (QCoreApplication::instance() == nullptr || poster == nullptr) {
        return;
    }

    if (mode == HTS_BL_CLOSE_HARVEST) {
        QMutexLocker lock(&bk().closeLock);
        bk().queuedHarvests.insert(id);
    }

    // Posted from any thread, so it runs after the current callback returns.
    QMetaObject::invokeMethod(poster, [id, mode]() {
        {
            QMutexLocker lock(&bk().closeLock);
            bk().queuedHarvests.remove(id);
        }

        Session *s = findSession(id);

        if (s == nullptr || s->state != State::Open) {
            return;
        }

        if (mode == HTS_BL_CLOSE_DISCARD) {
            discard(s);
        } else if (mode == HTS_BL_CLOSE_HARVEST) {
            harvest(s, HTS_BL_RESULT_DONE_HOST);
        } else {
            finish(s, HTS_BL_RESULT_BAD_REQUEST);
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

    if (runtimeAbsent()) {
        return HTS_BL_RESULT_NO_RUNTIME;
    }

    const QString key = keyOf(profile, mode);

    if (b.forgettingKeys.contains(key) || (mode != HTS_BL_PROFILE_MEMORY && b.pendingDelete.contains(folderOf(profile)))) {
        return HTS_BL_RESULT_BUSY;
    }

    Profile *p = b.profiles.value(key, nullptr);

    // Qt never reports the cookies a disk profile stored in an earlier run.
    if ((p != nullptr && p->earlierRun)
            || (p == nullptr && mode != HTS_BL_PROFILE_MEMORY && QDir(folderOf(profile)).exists())) {
        return HTS_BL_RESULT_UNSUPPORTED;
    }

    b.apiDepth++;

    for (const CookieCopy &k : copyCookies(p == nullptr ? QList<QNetworkCookie>() : jarOf(p))) {
        int32_t more = 0;
        inCallback([&]() {
            more = onCookie(ctx, &k.c);
        });

        if (more == 0) {
            break;
        }
    }

    b.apiDepth--;
    return HTS_BL_RESULT_OK;
}

// Unlike the macOS backend, this deletes any folder it is given, home and root included. HTTraQt passes only MEMORY.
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
    b.forgettingKeys.insert(key);
    Profile *p = b.profiles.value(key, nullptr);

    if (p != nullptr) {
        QList<hts_browser_login_id> ids;

        for (Session *o : sessionsOn(p)) {
            ids.append(o->id);
        }

        // A pumping callback may end any session, so keep ids.
        for (const hts_browser_login_id id : ids) {
            if (Session *s = findSession(id)) {
                discard(s);
            }
        }

        // A session already harvesting keeps its result.
        pump(HTS_BL_HARVEST_MAX_MS, [p]() {
            return sessionsOn(p).isEmpty();
        });

        if (sessionsOn(p).isEmpty()) {
            eraseGenAfterDialogs(p);
            dropProfile(p, noSession);
        }
    }

    int32_t result = HTS_BL_RESULT_OK;

    if (mode != HTS_BL_PROFILE_MEMORY) {
        const QString folder = folderOf(profile);
        bool gone = eraseFolder(folder);
        pump(static_cast<int>(qMin<uint32_t>(waitMs, INT_MAX)), [&]() {
            return gone || (gone = eraseFolder(folder));
        });

        if (gone) {
            b.pendingDelete.remove(folder);
        } else {
            b.pendingDelete.insert(folder);
            result = HTS_BL_RESULT_DEFERRED;
        }
    }

    b.forgettingKeys.remove(key);
    b.pumping = false;
    b.apiDepth--;
    runPendingTeardown();
    return result;
}

/// Ends every session and deletes every profile, pages first, before the QApplication goes.
void teardown()
{
    Backend &b = bk();

    // A callback's caller still uses its session, and a dialog's page must outlive it, so teardown waits.
    if (b.callbackDepth > 0 || b.jsDialogs > 0) {
        b.teardownPending = true;
        return;
    }

    b.teardownPending = false;
    b.quitting = true;

    for (const hts_browser_login_id id : b.sessions.keys()) {
        if (Session *s = findSession(id)) {
            finish(s, s->state == State::Open ? HTS_BL_RESULT_DISCARDED : s->result);
        }
    }

    // A pumping forget() still holds its profile, so it runs the rest once it returns.
    if (b.apiDepth > 0) {
        b.teardownPending = true;
    } else {
        const bool dropped = !b.profiles.isEmpty() || !b.doomed.isEmpty();
        deleteDoomed();

        for (Profile *p : b.profiles.values()) {
            dropProfile(p, noSession);
        }

        // Works around a Qt WebEngine crash at exit right after deleting profiles (QTWB-88).
        // A sleep, because an event pump here would run the host's timers inside aboutToQuit.
        if (dropped) {
            QThread::msleep(profileCloseMs);
        }
    }

    b.quitting = false;
}

void runPendingTeardown()
{
    bk().teardownPosted = false;

    if (bk().teardownPending && bk().callbackDepth == 0 && bk().jsDialogs == 0) {
        teardown();
    }
}

void postPendingTeardown()
{
    if (bk().teardownPosted) {
        return;
    }

    bk().teardownPosted = true;
    postLater(runPendingTeardown);
}

const hts_browser_login_api table = {
    sizeof(hts_browser_login_api), HTS_BROWSER_LOGIN_ABI, blAvailable, blOpen, blRun, blClose, blCookies, blForget
};

void makePoster()
{
    QCoreApplication *app = QCoreApplication::instance();

    if (bk().poster == nullptr && app != nullptr) {
        bk().poster = new QObject();
        bk().poster->moveToThread(app->thread());
        QObject::connect(app, &QCoreApplication::aboutToQuit, bk().poster, teardown);
    }
}

#ifdef HTS_BROWSER_LOGIN_TEST
/// screenshot() gives the page this long to paint.
const int paintMs = 200;

int32_t HTS_BL_CALL blConfigure(const hts_browser_login_test_config *config)
{
    Backend &b = bk();

    if (!onGuiThread() || b.callbackDepth > 0) {
        return HTS_BL_RESULT_BUSY;
    }

    if (config != nullptr && config->size < HTS_BL_TEST_CONFIG_SIZE_1) {
        return HTS_BL_RESULT_BAD_REQUEST;
    }

    const hts_browser_login_test_config defaults{};
    const hts_browser_login_test_config &c = config != nullptr ? *config : defaults;
    const auto text = [](const char *s) {
        return s == nullptr ? QByteArray() : QByteArray(s);
    };
    b.forceAbsent = c.force_absent;
    b.trace = c.on_trace;
    b.traceCtx = c.trace_ctx;
    b.width = c.width;
    b.height = c.height;
    b.acceptLanguage = text(c.accept_language);
    b.userAgent = text(c.user_agent);
    b.automation = text(c.automation_script);
    b.donePrefix = text(c.done_url_prefix);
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

    // Killing the renderer works on every Qt version, unlike chrome://crash. Qt reports pid 0 for an ended renderer.
    const qint64 pid = s->page == nullptr ? 0 : s->page->renderProcessPid();

    if (pid <= 0) {
        return HTS_BL_RESULT_NO_BROWSER;
    }

#ifdef Q_OS_WIN
    const HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
    const bool killed = process != nullptr && TerminateProcess(process, 1);

    if (process != nullptr) {
        CloseHandle(process);
    }
#else
    const bool killed = kill(static_cast<pid_t>(pid), SIGKILL) == 0;
#endif
    return killed ? HTS_BL_RESULT_OK : HTS_BL_RESULT_NO_BROWSER;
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
    pump(paintMs, []() {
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

void qtBrowserLoginBlockByFilter(bool on)
{
    blockByFilter = on;
}

void qtBrowserLoginHoldSettle(bool on)
{
    settleHeld = on;
}

void qtBrowserLoginEraseHook(bool (*hook)(const QString &folder))
{
    eraseHook = hook;
}
#endif
