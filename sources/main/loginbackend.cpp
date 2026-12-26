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
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

/// Is MEMBER of TABLE inside its size and set?
#define LOGIN_ENTRY(table, member) (HTS_BL_HAS(table, hts_browser_login_api, member) && (table)->member != nullptr)

/// Teardown ticks are timers rather than zero-delay posts, which would starve WM_TIMER on Windows.
static constexpr int teardownTickMs = 50;

const hts_browser_login_api *loginCheckTable(const hts_browser_login_api *table)
{
    if (table == nullptr || table->size < HTS_BL_API_SIZE_1 || table->abi != HTS_BROWSER_LOGIN_ABI) {
        return nullptr;
    }

    // run() is never called, so a backend may leave it out.
    if (!LOGIN_ENTRY(table, available) || !LOGIN_ENTRY(table, open) || !LOGIN_ENTRY(table, close)
            || !LOGIN_ENTRY(table, cookies) || !LOGIN_ENTRY(table, forget)) {
        return nullptr;
    }

    return table;
}

QString systemLoginLibrary()
{
#ifdef Q_OS_WIN
    // A full path, so a DLL in the working folder cannot stand in for it.
    return QDir::toNativeSeparators(QDir(QCoreApplication::applicationDirPath()).filePath("WhttBrowserLogin.dll"));
#else
    // macOS: the WKWebView backend's library goes here once it exists.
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

    // cookies.txt reads a leading dot as "include subdomains".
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

LoginBundle LoginSessionEnd::login(const QString &url) const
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
    b.paste = loginCookiesText(cookies);
    return b;
}

/// Returns the profile name of the project in PROJECTDIR, or "" for a profile of one window only.
static QString profileName(const QString &projectDir)
{
    // Refuse "..": cleanPath folds it lexically, but the kernel resolves it after symlinks.
    if (projectDir.isEmpty() || QDir::fromNativeSeparators(projectDir).split('/').contains("..")) {
        return QString();
    }

    return QDir::cleanPath(QDir(projectDir).absolutePath());
}

struct BrowserLoginHost::Session {
    BrowserLoginHost *host = nullptr;
    hts_browser_login_id id = 0;
    QString profile;
    QPointer<QWidget> parent;
    bool ownProfile = false;  ///< a profile made for this window alone, dropped when it ends
    LoginWindowRequest request;
    LoginSessionEnd end;
};

/// Counts a running backend callback.
class CallbackScope
{
    public:
        explicit CallbackScope(int &depth) : depth(depth)
        {
            depth++;
        }
        ~CallbackScope()
        {
            depth--;
        }

    private:
        int &depth;
};

BrowserLoginHost::BrowserLoginHost(QObject *parent) : QObject(parent), teardown(new QTimer(this))
{
    teardown->setSingleShot(true);
    connect(teardown, &QTimer::timeout, this, &BrowserLoginHost::tick);
}

BrowserLoginHost::~BrowserLoginHost()
{
    // A backend still running a window keeps its code and its contexts, rather than call into freed memory.
    if (sessions.isEmpty() && pumping == 0) {
        unload();
    }
}

bool BrowserLoginHost::pick(const QString &libraryPath, hts_browser_login_get_fn inProcessGet)
{
    loadError.clear();

    if (!libraryPath.isEmpty()) {
        std::unique_ptr<QLibrary> lib(new QLibrary(libraryPath));

        if (!lib->load()) {
            loadError = lib->errorString();
        } else {
            const auto get = reinterpret_cast<hts_browser_login_get_fn>(lib->resolve(HTS_BROWSER_LOGIN_ENTRY));
            const hts_browser_login_api *table = get != nullptr ? loginCheckTable(get(HTS_BROWSER_LOGIN_ABI)) : nullptr;

            if (table != nullptr) {
                api = table;
                library = lib.release();
                return true;
            }

            loadError = get == nullptr ? QString("no %1 entry").arg(HTS_BROWSER_LOGIN_ENTRY)
                        : QString("no usable table for ABI %1").arg(HTS_BROWSER_LOGIN_ABI);
            lib->unload();
        }
    }

    const hts_browser_login_api *table = inProcessGet != nullptr ? loginCheckTable(inProcessGet(HTS_BROWSER_LOGIN_ABI))
                                         : nullptr;

    if (table != nullptr) {
        api = table;
        return true;
    }

    return false;
}

bool BrowserLoginHost::hasBackend() const
{
    return api != nullptr;
}

QString BrowserLoginHost::libraryError() const
{
    return loadError;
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

hts_browser_login_id BrowserLoginHost::open(const LoginWindowRequest &request, int32_t *result)
{
    int32_t code = HTS_BL_RESULT_NO_RUNTIME;
    hts_browser_login_id id = 0;

    if (api != nullptr && !finishing) {
        std::unique_ptr<Session> s(new Session);
        s->host = this;
        s->profile = profileName(request.project);

        // A NULL profile is the backend's shared default, so a window without a project gets a name of its own.
        if (s->profile.isEmpty()) {
            s->profile = QString("httraqt-window-%1").arg(++privateProfiles);
            s->ownProfile = true;
        }
        s->parent = request.parent;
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
        r.parent = request.parent == nullptr ? nullptr : reinterpret_cast<void *>(request.parent->window()->winId());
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

        code = HTS_BL_RESULT_NONE;
        id = api->open(&r, &code);

        if (id != 0) {
            s->id = id;

            usedProfiles.insert(s->profile);

            sessions.insert(id, s.release());
        }
    }

    if (result != nullptr) {
        *result = code;
    }

    return id;
}

void BrowserLoginHost::close(hts_browser_login_id id, int32_t mode)
{
    if (api != nullptr && sessions.contains(id)) {
        api->close(id, mode);
    }
}

bool BrowserLoginHost::isOpen(hts_browser_login_id id) const
{
    return sessions.contains(id);
}

namespace
{
struct CookieRead {
    int *depth;
    QList<QNetworkCookie> *cookies;
};
}

static int32_t HTS_BL_CALL readCookie(void *ctx, const hts_browser_login_cookie *cookie)
{
    CookieRead *read = static_cast<CookieRead *>(ctx);
    CallbackScope scope(*read->depth);
    const QNetworkCookie c = loginCookieFrom(cookie);

    if (!c.name().isEmpty()) {
        read->cookies->append(c);
    }

    return 1;
}

QList<QNetworkCookie> BrowserLoginHost::cookies(const QString &project)
{
    QList<QNetworkCookie> list;
    const QString profile = profileName(project);

    if (api == nullptr || profile.isEmpty() || inCallback()) {
        return list;
    }

    CookieRead read = {&callbackDepth, &list};
    const QByteArray name = profile.toUtf8();
    pumping++;
    const int32_t r = api->cookies(name.constData(), HTS_BL_PROFILE_MEMORY, &readCookie, &read);
    pumping--;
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

bool BrowserLoginHost::teardownBlocked(const QSet<QString> &profiles, bool all) const
{
    // A tick may run inside a callback, a pumping call or a dialog's loop, and none of them may see the backend move.
    if (callbackDepth > 0 || pumping > 0 || QApplication::activeModalWidget() != nullptr) {
        return true;
    }

    for (const Session *s : sessions) {
        if (all || profiles.contains(s->profile)) {
            return true;
        }
    }

    return false;
}

void BrowserLoginHost::tick()
{
    if (api == nullptr) {
        finished = finishing;
        return;
    }

    // A close() posted before the window could take it may be lost, so every tick asks again.
    for (const Session *s : sessions) {
        if (finishing || pendingForget.contains(s->profile)) {
            api->close(s->id, HTS_BL_CLOSE_DISCARD);
        }
    }

    if (teardownBlocked(pendingForget, finishing)) {
        teardown->start(teardownTickMs);
        return;
    }

    const QSet<QString> take = pendingForget;
    pendingForget.clear();
    pumping++;

    for (const QString &p : take) {
        const QByteArray name = p.toUtf8();

        if (api->forget(name.constData(), HTS_BL_PROFILE_MEMORY, 0) == HTS_BL_RESULT_BUSY) {
            pendingForget.insert(p);
        } else {
            usedProfiles.remove(p);
        }
    }

    pumping--;

    if (!pendingForget.isEmpty()) {
        teardown->start(teardownTickMs);
    } else if (finishing) {
        unload();
        finished = true;
    }
}

bool BrowserLoginHost::finish(int maxMs)
{
    if (finished || api == nullptr) {
        finishing = finished = true;
        return true;
    }

    if (inCallback()) {
        return false;
    }

    finishing = true;
    pendingForget.unite(usedProfiles);

    for (const Session *s : sessions) {
        api->close(s->id, HTS_BL_CLOSE_DISCARD);
    }

    teardown->start(teardownTickMs);
    QElapsedTimer clock;
    clock.start();
    QEventLoop loop;
    QTimer poll;
    connect(&poll, &QTimer::timeout, &loop, [&]() {
        if (finished || clock.elapsed() >= maxMs) {
            loop.quit();
        }
    });
    poll.start(10);
    loop.exec();
    return finished;
}

void BrowserLoginHost::unload()
{
    api = nullptr;

    if (library != nullptr) {
        library->unload();
        delete library;
        library = nullptr;
    }
}

void BrowserLoginHost::post(Session *s, std::function<void()> f)
{
    QPointer<QWidget> parent = s->parent;
    QTimer::singleShot(0, this, [this, parent, f]() {
        f();
#ifdef Q_OS_WIN

        // A Win32 modal dialog owned by the parent enables it again when it closes, even with a login window open.
        if (library != nullptr && parent != nullptr) {
            for (const Session *open : sessions) {
                if (open->parent == parent) {
                    EnableWindow(reinterpret_cast<HWND>(parent->winId()), FALSE);
                    break;
                }
            }
        }

#else
        (void) parent;
#endif
    });
}

int32_t HTS_BL_CALL BrowserLoginHost::onCookie(void *ctx, const hts_browser_login_cookie *cookie)
{
    Session *s = static_cast<Session *>(ctx);
    CallbackScope scope(s->host->callbackDepth);
    const QNetworkCookie c = loginCookieFrom(cookie);

    if (!c.name().isEmpty()) {
        s->end.cookies.append(c);
    }

    return 1;
}

int32_t HTS_BL_CALL BrowserLoginHost::onPage(void *ctx, const char *site)
{
    Session *s = static_cast<Session *>(ctx);
    CallbackScope scope(s->host->callbackDepth);
    const QUrl u(QString::fromUtf8(site != nullptr ? site : ""));

    if (isWebUrl(u)) {
        s->end.sites.append(u);
    }

    return 1;
}

void HTS_BL_CALL BrowserLoginHost::onInfo(void *ctx, const char *key, const char *value)
{
    Session *s = static_cast<Session *>(ctx);
    CallbackScope scope(s->host->callbackDepth);
    const QByteArray k(key != nullptr ? key : "");
    const QString v = QString::fromUtf8(value != nullptr ? value : "");

    if (k == "user-agent") {
        s->end.userAgent = v;
    } else if (k == "final-url") {
        s->end.finalUrl = QUrl(v);
    }
}

void HTS_BL_CALL BrowserLoginHost::onHelp(void *ctx, hts_browser_login_id id)
{
    (void) id;
    Session *s = static_cast<Session *>(ctx);
    CallbackScope scope(s->host->callbackDepth);
    s->host->post(s, s->request.onHelp);
}

void HTS_BL_CALL BrowserLoginHost::onClear(void *ctx, hts_browser_login_id id,
        const hts_browser_login_cookie *const *cookies, size_t count)
{
    (void) id;
    Session *s = static_cast<Session *>(ctx);
    CallbackScope scope(s->host->callbackDepth);
    QList<QNetworkCookie> held;

    for (size_t i = 0; cookies != nullptr && i < count; i++) {
        const QNetworkCookie c = loginCookieFrom(cookies[i]);

        if (!c.name().isEmpty()) {
            held.append(c);
        }
    }

    if (s->request.onClear) {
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
    CallbackScope scope(host->callbackDepth);
    s->end.result = result;
    host->sessions.remove(id);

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
