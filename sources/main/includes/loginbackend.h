// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LOGINBACKEND_H
#define LOGINBACKEND_H

#include <QList>
#include <QMap>
#include <QNetworkCookie>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QUrl>
#include <functional>
#include <memory>
#include "htsbrowserlogin.h"
#include "loginbundle.h"

class QLibrary;
class QTimer;
class QWidget;

/// Returns the in-process Qt WebEngine backend's table for ABI, or null when it does not serve ABI.
/// The Qt backend defines it, only in builds with HTTRAQT_LOGIN_BROWSER_BUILT.
const hts_browser_login_api *qtBrowserLoginTable(uint32_t abi);

/// Returns TABLE when the host can use it: our ABI, at least the ABI 1 size, and every entry it calls. Else null.
const hts_browser_login_api *loginCheckTable(const hts_browser_login_api *table);

/// Returns the system backend this platform loads, or "" when it has none.
/// Windows: WhttBrowserLogin.dll beside the program. macOS: the WKWebView backend in the app bundle's PlugIns folder.
QString systemLoginLibrary();

/// Returns COOKIE as a Qt cookie, or a null cookie when its size is below the ABI 1 size.
QNetworkCookie loginCookieFrom(const hts_browser_login_cookie *cookie);

/// Holds what one login window reported when it ended.
struct LoginSessionEnd {
    int32_t result = HTS_BL_RESULT_NONE;
    QList<QUrl> sites;
    QList<QNetworkCookie> cookies;
    QString userAgent;
    QString finalUrl;

    /// Did the user press Done? HTTraQt keeps no other harvest.
    bool done() const
    {
        return result == HTS_BL_RESULT_DONE_BUTTON;
    }
    /// Returns the login bundle to save for URL, still unnamed: the sites, then one https host per cookie domain.
    LoginBundle bundle(const QString &url) const;
};

/// Holds what the host asks a login window for.
struct LoginWindowRequest {
    QWidget *parent = nullptr;
    QUrl url;
    /// The project folder, whose windows share one in-memory profile, or "" for a profile of this window only.
    QString project;
    /// Translated texts, indexed by HTS_BL_TEXT_*.
    QStringList texts;
    /// Null hides the Help button.
    std::function<void()> onHelp;
    /// Gets the cookies the profile held before Clear wiped it.
    std::function<void(const QList<QNetworkCookie> &)> onClear;
    std::function<void(const LoginSessionEnd &)> onFinished;
};

/// Holds what open() did: the new window's id, or 0 with the HTS_BL_RESULT_* code that refused it.
struct LoginOpen {
    hts_browser_login_id id = 0;
    int32_t result = HTS_BL_RESULT_NONE;
};

/// The host side of the browser login API: it picks a backend and runs its windows by the spec's rules.
/// Every request callback runs from a posted event, never inside the backend's callback, so it may open dialogs.
/// Profile teardown waits on a re-arming timer until no window, no pumping call and no modal dialog is left.
class BrowserLoginHost : public QObject
{
        Q_OBJECT

    public:
        explicit BrowserLoginHost(QObject *parent = nullptr);
        /// Forgets every profile used, then unloads the library unless a window it runs is still open.
        /// It cannot wait for the windows to end, so the owner calls finish() before it destroys any request parent.
        ~BrowserLoginHost() override;

        /// Uses the library at PATH when it loads and serves our ABI, else the table INPROCESS gives, if any.
        /// With INPROCESS, the library must also find its runtime.
        /// WHY, when given, gets why the library was refused, or "". Returns false when neither is usable,
        /// or when a backend is already picked. A backend serves one live host only, because its pumping calls do not nest.
        /// A library whose window outlived its host serves no later host. A refused library stays loaded.
        bool pick(const QString &path, hts_browser_login_get_fn inProcess, QString *why = nullptr);
        /// Is a backend picked?
        bool hasBackend() const;
        /// Is the backend's browser runtime installed? VERSION, when given, gets its version.
        bool available(QString *version = nullptr) const;

        /// Opens a login window for REQUEST.
        LoginOpen open(const LoginWindowRequest &request);
        /// Asks window ID to end with MODE (HTS_BL_CLOSE_*). It ends later, through onFinished.
        void close(hts_browser_login_id id, int32_t mode);
        /// Returns the cookies PROJECT's profile holds, or none when the backend cannot read them now.
        QList<QNetworkCookie> cookies(const QString &project);
        /// Closes PROJECT's windows, then drops its profile once they have ended.
        void forget(const QString &project);
        /// Closes every window and drops every profile used, then unloads the backend.
        /// Runs the event loop for at most MAXMS. The owner calls it after QApplication::exec() has returned,
        /// and before it destroys any request parent. Returns false when it timed out, when the host was deleted
        /// meanwhile, or when the event loop cannot run because quit() was called.
        bool finish(int maxMs);

    private:
        struct Session;
        struct Pump;
        enum class Teardown { Running, Finishing, Done };

        static int32_t HTS_BL_CALL onCookie(void *ctx, const hts_browser_login_cookie *cookie);
        static int32_t HTS_BL_CALL onPage(void *ctx, const char *site);
        static void HTS_BL_CALL onInfo(void *ctx, const char *key, const char *value);
        static void HTS_BL_CALL onHelp(void *ctx, hts_browser_login_id id);
        static void HTS_BL_CALL onClear(void *ctx, hts_browser_login_id id,
                                        const hts_browser_login_cookie *const *cookies, size_t count);
        static void HTS_BL_CALL onFinished(void *ctx, hts_browser_login_id id, int32_t result);

        /// Runs F later, outside the backend's callback, then disables a Win32 parent again if a window is still on it.
        void post(Session *s, const std::function<void()> &f);
        /// One teardown tick: closes the windows again, then forgets the pending profiles once nothing blocks.
        void tick();
        void unload();
        /// Ends a pumping call, and returns false when the host was deleted in it.
        /// It then releases the backend that the destructor left in PUMP.
        static bool hostSurvivedPump(const QPointer<BrowserLoginHost> &alive, Pump &pump);
        /// Closes the windows on PROFILE, then drops it once they have ended.
        void forgetProfile(const QString &profile);

        const hts_browser_login_api *api = nullptr;
        QLibrary *library = nullptr;
        QMap<hts_browser_login_id, Session *> sessions;
        QSet<QString> usedProfiles;
        QSet<QString> pendingForget;
        Teardown state = Teardown::Running;
        std::shared_ptr<Pump> pump;
        QTimer *teardown;
};

#endif
