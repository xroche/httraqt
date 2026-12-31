// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/loginbackend.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QLibrary>
#include <QPointer>
#include <QTimeZone>
#include <QTimer>
#include <QWidget>
#include <memory>
#include <utility>
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

/// Teardown ticks are timers rather than zero-delay posts, which would starve WM_TIMER on Windows.
static constexpr int teardownTickMs = 50;

const hts_browser_login_api *loginCheckTable(const hts_browser_login_api *table)
{
    if (table == nullptr || table->size < HTS_BL_API_SIZE_1 || table->abi != HTS_BROWSER_LOGIN_ABI) {
        return nullptr;
    }

    // run() is never called, so a backend may leave it out.
    if (table->available == nullptr || table->open == nullptr || table->close == nullptr || table->cookies == nullptr
            || table->forget == nullptr) {
        return nullptr;
    }

    return table;
}

QString systemLoginLibrary()
{
#ifdef Q_OS_WIN
    // A full path, so a DLL in the working folder cannot stand in for it.
    return QDir::toNativeSeparators(QDir(QCoreApplication::applicationDirPath()).filePath("WhttBrowserLogin.dll"));
#elif defined(Q_OS_MACOS)
    const QString dir = QCoreApplication::applicationDirPath();
    // Outside an app bundle, ../PlugIns could be any folder.
    return dir.endsWith(".app/Contents/MacOS") ? QDir::cleanPath(dir + "/../PlugIns/libhtsbrowserlogin-wk.dylib") : QString();
#else
    return QString();
#endif
}

QNetworkCookie loginCookieFrom(const hts_browser_login_cookie *cookie)
{
    if (cookie == nullptr || cookie->size < HTS_BL_COOKIE_SIZE_1 || cookie->name == nullptr || cookie->name[0] == '\0') {
        return QNetworkCookie();
    }

    QNetworkCookie c(QByteArray(cookie->name), QByteArray(cookie->value != nullptr ? cookie->value : ""));
    QString domain = QString::fromUtf8(cookie->domain != nullptr ? cookie->domain : "");

    // A leading dot marks subdomains.
    if (cookie->host_only) {
        while (domain.startsWith('.')) {
            domain.remove(0, 1);
        }
    } else if (!domain.isEmpty() && !domain.startsWith('.')) {
        domain.prepend('.');
    }

    c.setDomain(domain);
    c.setPath(QString::fromUtf8(cookie->path != nullptr ? cookie->path : "/"));
    c.setSecure(cookie->secure != 0);
    c.setHttpOnly(cookie->http_only != 0);

    if (cookie->expires >= 0) {
        c.setExpirationDate(QDateTime::fromSecsSinceEpoch(cookie->expires, QTimeZone::utc()));
    }

    switch (cookie->same_site) {
        case HTS_BL_SAMESITE_NONE:
            c.setSameSitePolicy(QNetworkCookie::SameSite::None);
            break;

        case HTS_BL_SAMESITE_LAX:
            c.setSameSitePolicy(QNetworkCookie::SameSite::Lax);
            break;

        case HTS_BL_SAMESITE_STRICT:
            c.setSameSitePolicy(QNetworkCookie::SameSite::Strict);
            break;

        default:
            break;
    }

    return c;
}

LoginBundle LoginSessionEnd::bundle(const QString &url) const
{
    // A redirect may pass through a host without a page, but the host still sets cookies.
    QList<QUrl> hosts = sites;

    for (const QNetworkCookie &c : cookies) {
        QUrl u;
        u.setScheme("https");
        u.setHost(c.domain().startsWith('.') ? c.domain().mid(1) : c.domain());
        hosts.append(u);
    }

    LoginBundle b;
    b.url = url;
    b.agent = userAgent;
    b.hosts = loginHostList(hosts, loginMaxHosts);
    b.cookies = loginCookies(cookies);
    return b;
}

/// Returns the profile name of the project in PROJECTDIR, or "" for a profile of one window only.
static QString profileName(const QString &projectDir)
{
    // Refuse "..": absolutePath() folds it lexically, but the kernel resolves it after symlinks.
    if (projectDir.isEmpty() || QDir::fromNativeSeparators(projectDir).split('/').contains("..")) {
        return QString();
    }

    // Without a working directory, absolutePath() returns a relative path, which may be a private window's name.
    const QString path = QDir(projectDir).absolutePath();
    return QDir::isAbsolutePath(path) ? path : QString();
}

struct BrowserLoginHost::Session {
    BrowserLoginHost *host = nullptr;  ///< Is null once the host is gone, because the backend may still call this session.
    hts_browser_login_id id = 0;
    QString profile;
    bool ownProfile = false;  ///< Is the profile this window's alone, dropped when it ends?
    LoginWindowRequest request;
    LoginSessionEnd end;
};

/// Counts the host's pumping calls. A destroyed host leaves its backend here, and the outermost call releases it.
struct BrowserLoginHost::Pump {
    int depth = 0;
    const hts_browser_login_api *api = nullptr;
    QLibrary *library = nullptr;
    QSet<QString> profiles;

    void release();
};

static const char orphanWarning[] = "Browser login: the host is gone while a login window is open; call finish() first";

/// Holds the backend tables that a live host uses.
static QSet<const hts_browser_login_api *> &heldBackends()
{
    static QSet<const hts_browser_login_api *> held;
    return held;
}

void BrowserLoginHost::Pump::release()
{
    const hts_browser_login_api *table = std::exchange(api, nullptr);
    const QSet<QString> take = std::exchange(profiles, QSet<QString>());
    bool clean = true;

    for (const QString &p : take) {
        clean = table->forget(p.toUtf8().constData(), HTS_BL_PROFILE_MEMORY, 0) != HTS_BL_RESULT_BUSY && clean;
    }

    // The backend stays held until these forgets returned, because another host's calls would meanwhile get BUSY.
    // An orphaned window keeps a library held for good, because Qt 6.4's unload() from a later host would unmap it.
    if (clean || library == nullptr) {
        heldBackends().remove(table);
    }

    // Every open window has a listed profile, so no BUSY means none is left.
    if (!clean) {
        qWarning("%s", orphanWarning);
    } else if (library != nullptr) {
        library->unload();
    }

    // Without unload(), deleting the QLibrary keeps the code mapped for an orphaned window.
    delete library;
    library = nullptr;
}

BrowserLoginHost::BrowserLoginHost(QObject *parent) : QObject(parent), pump(new Pump), teardown(new QTimer(this))
{
    teardown->setSingleShot(true);
    connect(teardown, &QTimer::timeout, this, &BrowserLoginHost::tick);
}

BrowserLoginHost::~BrowserLoginHost()
{
    teardown->stop();
    // Deliveries still queued would run inside release() below, on a host being destroyed.
    QCoreApplication::removePostedEvents(this, QEvent::MetaCall);

    if (api == nullptr) {
        return;
    }

    for (Session *s : sessions) {
        s->host = nullptr;
        api->close(s->id, HTS_BL_CLOSE_DISCARD);
    }

    pump->api = api;
    pump->library = library;
    pump->profiles.unite(usedProfiles);
    pump->profiles.unite(pendingForget);

    // Inside a pumping call the backend answers BUSY, so the outermost call releases it once it returned.
    if (pump->depth == 0) {
        pump->release();
    }
}

bool BrowserLoginHost::hostSurvivedPump(const QPointer<BrowserLoginHost> &alive, Pump &pump)
{
    pump.depth--;

    if (!alive.isNull()) {
        return true;
    }

    // A nested pumping call answers BUSY without pumping, so the host can only die in the outermost one.
    pump.release();
    return false;
}

bool BrowserLoginHost::pick(const QString &path, hts_browser_login_get_fn inProcess, QString *why)
{
    QString reason;
    const hts_browser_login_api *table = nullptr;
    // A refused load is never unloaded, because Qt 6.4's unload() would unmap a library that another host still runs.
    std::unique_ptr<QLibrary> lib;

    // A second backend would orphan the first one's windows and profiles.
    if (api != nullptr) {
        if (why != nullptr) {
            *why = "a backend is already picked";
        }

        return false;
    }

    if (!path.isEmpty()) {
        lib.reset(new QLibrary(path));

        if (!lib->load()) {
            reason = lib->errorString();
            lib.reset();
        } else {
            const auto get = reinterpret_cast<hts_browser_login_get_fn>(lib->resolve(HTS_BROWSER_LOGIN_ENTRY));
            table = get != nullptr ? loginCheckTable(get(HTS_BROWSER_LOGIN_ABI)) : nullptr;

            if (table == nullptr) {
                reason = get == nullptr ? QString("no %1 entry").arg(HTS_BROWSER_LOGIN_ENTRY)
                         : QString("no usable table for ABI %1").arg(HTS_BROWSER_LOGIN_ABI);
                lib.reset();
            } else if (inProcess != nullptr && table->available(nullptr, 0) == 0) {
                // The in-process browser still logs in on a PC without the library's runtime.
                reason = "the library finds no browser runtime";
                table = nullptr;
                lib.reset();
            }
        }
    }

    if (table == nullptr && inProcess != nullptr) {
        table = loginCheckTable(inProcess(HTS_BROWSER_LOGIN_ABI));
    }

    if (table != nullptr && heldBackends().contains(table)) {
        reason = "another host holds this backend";
        table = nullptr;
        lib.reset();
    }

    if (why != nullptr) {
        *why = reason;
    }

    if (table == nullptr) {
        return false;
    }

    api = table;
    heldBackends().insert(api);
    library = lib.release();
    return true;
}

bool BrowserLoginHost::hasBackend() const
{
    return api != nullptr;
}

bool BrowserLoginHost::available(QString *version) const
{
    if (api == nullptr) {
        return false;
    }

    char text[HTS_BL_VERSION_MAX] = "";
    const bool yes = api->available(text, sizeof(text)) != 0;
    text[sizeof(text) - 1] = '\0';

    if (version != nullptr) {
        *version = QString::fromUtf8(text);
    }

    return yes;
}

LoginOpen BrowserLoginHost::open(const LoginWindowRequest &request)
{
    LoginOpen opened;
    opened.result = HTS_BL_RESULT_NO_RUNTIME;

    if (api != nullptr && state == Teardown::Running) {
        std::unique_ptr<Session> s(new Session);
        s->host = this;
        s->profile = profileName(request.project);

        // A NULL profile is the backend's shared default, so a window without a project gets a name of its own.
        if (s->profile.isEmpty()) {
            // The count is process-wide, because a dead host's orphaned window may still run on its name.
            static int privateProfiles = 0;
            s->profile = QString("httraqt-window-%1").arg(++privateProfiles);
            s->ownProfile = true;
        }

        s->request = request;

        const QByteArray url = request.url.toString(QUrl::FullyEncoded).toUtf8();
        const QByteArray profile = s->profile.toUtf8();
        std::vector<QByteArray> texts;
        std::vector<const char *> textPtrs;

        for (const QString &t : request.texts) {
            texts.push_back(t.toUtf8());
        }

        for (const QByteArray &t : texts) {
            textPtrs.push_back(t.isEmpty() ? nullptr : t.constData());
        }

        hts_browser_login_request r = {};
        r.size = sizeof(r);
        r.profile_mode = HTS_BL_PROFILE_MEMORY;
        r.parent = request.parent == nullptr ? nullptr : reinterpret_cast<void *>(request.parent->window()->winId()); // NOLINT(performance-no-int-to-ptr)
        r.url = url.isEmpty() ? nullptr : url.constData();
        r.profile = profile.constData();
        r.texts = textPtrs.empty() ? nullptr : textPtrs.data();
        r.text_count = textPtrs.size();
        r.ctx = s.get();
        r.on_help = request.onHelp ? &BrowserLoginHost::onHelp : nullptr;
        r.on_clear = &BrowserLoginHost::onClear;
        r.on_page = &BrowserLoginHost::onPage;
        r.on_info = &BrowserLoginHost::onInfo;
        r.on_cookie = &BrowserLoginHost::onCookie;
        r.on_finished = &BrowserLoginHost::onFinished;

        opened.result = HTS_BL_RESULT_NONE;
        opened.id = api->open(&r, &opened.result);

        if (opened.id != 0) {
            usedProfiles.insert(s->profile);
        }

        // An id already set means the session ended inside open().
        if (opened.id != 0 && s->id == 0) {
            s->id = opened.id;
            sessions.insert(opened.id, s.release());
        } else if (opened.id != 0) {
            // Its end is dropped, so the caller must not wait for one.
            opened.id = 0;
        }
    }

    return opened;
}

void BrowserLoginHost::close(hts_browser_login_id id, int32_t mode)
{
    if (api != nullptr && sessions.contains(id)) {
        api->close(id, mode);
    }
}

static int32_t HTS_BL_CALL readCookie(void *ctx, const hts_browser_login_cookie *cookie)
{
    const QNetworkCookie c = loginCookieFrom(cookie);

    if (!c.name().isEmpty()) {
        static_cast<QList<QNetworkCookie> *>(ctx)->append(c);
    }

    return 1;
}

QList<QNetworkCookie> BrowserLoginHost::cookies(const QString &project)
{
    QList<QNetworkCookie> list;
    const QString profile = profileName(project);

    if (api == nullptr || profile.isEmpty()) {
        return list;
    }

    const QByteArray name = profile.toUtf8();
    const QPointer<BrowserLoginHost> alive(this);
    const std::shared_ptr<Pump> keep = pump;
    // Reading a profile may create it in the backend.
    usedProfiles.insert(profile);
    keep->depth++;
    const int32_t r = api->cookies(name.constData(), HTS_BL_PROFILE_MEMORY, &readCookie, &list);

    if (!hostSurvivedPump(alive, *keep)) {
        return QList<QNetworkCookie>();
    }

    return r == HTS_BL_RESULT_OK ? list : QList<QNetworkCookie>();
}

void BrowserLoginHost::forget(const QString &project)
{
    forgetProfile(profileName(project));
}

void BrowserLoginHost::forgetProfile(const QString &profile)
{
    if (api == nullptr || profile.isEmpty()) {
        return;
    }

    for (Session *s : sessions) {
        if (s->profile == profile) {
            api->close(s->id, HTS_BL_CLOSE_DISCARD);
        }
    }

    pendingForget.insert(profile);

    if (!teardown->isActive()) {
        teardown->start(teardownTickMs);
    }
}

void BrowserLoginHost::tick()
{
    if (api == nullptr) {
        return;
    }

    const bool all = state == Teardown::Finishing;
    bool waiting = false;

    // A close() posted before the window could take it may be lost, so every tick asks again.
    for (const Session *s : sessions) {
        if (all || pendingForget.contains(s->profile)) {
            api->close(s->id, HTS_BL_CLOSE_DISCARD);
            waiting = true;
        }
    }

    // A tick may run inside a pumping call or a dialog's loop, and neither may see the backend move.
    if (waiting || pump->depth > 0 || QApplication::activeModalWidget() != nullptr) {
        teardown->start(teardownTickMs);
        return;
    }

    const QPointer<BrowserLoginHost> alive(this);
    const std::shared_ptr<Pump> keep = pump;

    for (const QString &p : QSet<QString>(pendingForget)) {
        // Unlist P first, so that a window opened during forget() lists it again.
        usedProfiles.remove(p);
        keep->depth++;
        const int32_t r = api->forget(p.toUtf8().constData(), HTS_BL_PROFILE_MEMORY, 0);

        if (!hostSurvivedPump(alive, *keep)) {
            return;
        }

        if (r != HTS_BL_RESULT_BUSY) {
            pendingForget.remove(p);
        }
    }

    // finish() forgets every profile used, also one that a cookies() call meanwhile used.
    if (all) {
        pendingForget.unite(usedProfiles);
    }

    if (!pendingForget.isEmpty()) {
        teardown->start(teardownTickMs);
    } else if (all) {
        unload();
        state = Teardown::Done;
    }
}

bool BrowserLoginHost::finish(int maxMs)
{
    if (state == Teardown::Done || api == nullptr) {
        state = Teardown::Done;
        return true;
    }

    state = Teardown::Finishing;

    for (const Session *s : sessions) {
        api->close(s->id, HTS_BL_CLOSE_DISCARD);
    }

    teardown->start(teardownTickMs);
    QElapsedTimer clock;
    clock.start();
    QEventLoop loop;
    QTimer poll;
    bool pumped = false;
    const QPointer<BrowserLoginHost> alive(this);
    connect(&poll, &QTimer::timeout, &loop, [&]() {
        pumped = true;

        if (alive.isNull() || state == Teardown::Done || clock.elapsed() >= maxMs) {
            loop.quit();
        }
    });
    poll.start(10);
    loop.exec();

    // A delivery, or a deleteLater() queued before, may have deleted the host.
    if (alive.isNull()) {
        return false;
    }

    // After quit(), until exec() returns, every new event loop returns at once.
    if (!pumped) {
        qWarning("Browser login: finish() cannot run the event loop after quit(), so no profile was forgotten");
        return false;
    }

    return state == Teardown::Done;
}

void BrowserLoginHost::unload()
{
    heldBackends().remove(api);
    api = nullptr;

    if (library != nullptr) {
        library->unload();
        delete library;
        library = nullptr;
    }
}

void BrowserLoginHost::post(Session *s, const std::function<void()> &f)
{
    const QPointer<QWidget> parent = s->request.parent;
    const QPointer<BrowserLoginHost> self(this);
    QTimer::singleShot(0, this, [self, parent, f]() {
        f();

        // F may have deleted the host or the parent.
        if (self.isNull() || parent.isNull()) {
            return;
        }

        for (const Session *open : self->sessions) {
            if (open->request.parent == parent) {
#ifdef Q_OS_WIN

                // A Win32 modal dialog owned by the parent enables it again when it closes, even with a login window open.
                if (self->library != nullptr) {
                    EnableWindow(reinterpret_cast<HWND>(parent->window()->winId()), FALSE);
                }

#endif
                break;
            }
        }
    });
}

int32_t HTS_BL_CALL BrowserLoginHost::onCookie(void *ctx, const hts_browser_login_cookie *cookie)
{
    Session *s = static_cast<Session *>(ctx);
    const QNetworkCookie c = loginCookieFrom(cookie);

    if (!c.name().isEmpty()) {
        s->end.cookies.append(c);
    }

    return 1;
}

int32_t HTS_BL_CALL BrowserLoginHost::onPage(void *ctx, const char *site)
{
    Session *s = static_cast<Session *>(ctx);
    const QUrl u(QString::fromUtf8(site != nullptr ? site : ""));

    if (isWebUrl(u)) {
        s->end.sites.append(u);
    }

    return 1;
}

void HTS_BL_CALL BrowserLoginHost::onInfo(void *ctx, const char *key, const char *value)
{
    Session *s = static_cast<Session *>(ctx);
    const QByteArray k(key != nullptr ? key : "");
    const QString v = QString::fromUtf8(value != nullptr ? value : "");

    if (k == "user-agent") {
        s->end.userAgent = v;
    } else if (k == "final-url") {
        s->end.finalUrl = v;
    }
}

void HTS_BL_CALL BrowserLoginHost::onHelp(void *ctx, hts_browser_login_id id)
{
    (void) id;
    Session *s = static_cast<Session *>(ctx);

    if (s->host != nullptr) {
        s->host->post(s, s->request.onHelp);
    }
}

void HTS_BL_CALL BrowserLoginHost::onClear(void *ctx, hts_browser_login_id id,
        const hts_browser_login_cookie *const *cookies, size_t count)
{
    (void) id;
    Session *s = static_cast<Session *>(ctx);
    QList<QNetworkCookie> held;

    for (size_t i = 0; cookies != nullptr && i < count; i++) {
        const QNetworkCookie c = loginCookieFrom(cookies[i]);

        if (!c.name().isEmpty()) {
            held.append(c);
        }
    }

    if (s->host != nullptr && s->request.onClear) {
        const std::function<void(const QList<QNetworkCookie> &)> f = s->request.onClear;
        s->host->post(s, [f, held]() {
            f(held);
        });
    }
}

void HTS_BL_CALL BrowserLoginHost::onFinished(void *ctx, hts_browser_login_id id, int32_t result)
{
    Session *s = static_cast<Session *>(ctx);
    BrowserLoginHost *host = s->host;

    // The spec forbids an end inside open(), so open() keeps the session and drops it.
    if (s->id == 0) {
        s->id = id;
        return;
    }

    if (host != nullptr) {
        host->sessions.remove(id);
    }

    // A host gone, or being destroyed, delivers nothing.
    if (host == nullptr) {
        delete s;
        return;
    }

    s->end.result = result;

    if (s->ownProfile) {
        host->forgetProfile(s->profile);
    }
    // The session's context must outlive this callback, so it goes with the posted delivery.
    std::shared_ptr<Session> owned(s);
    host->post(s, [owned]() {
        if (owned->request.onFinished) {
            owned->request.onFinished(owned->end);
        }
    });
}
