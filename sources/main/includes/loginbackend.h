// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LOGINBACKEND_H
#define LOGINBACKEND_H

#include <QList>
#include <QMap>
#include <QNetworkCookie>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QUrl>
#include <functional>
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
/// Windows: WhttBrowserLogin.dll beside the program. macOS: none until the WKWebView backend exists.
QString systemLoginLibrary();

/// Returns COOKIE as a Qt cookie, or a null cookie when its size is below the ABI 1 size.
QNetworkCookie loginCookieFrom(const hts_browser_login_cookie *cookie);

/// What one login window reported when it ended.
struct LoginSessionEnd {
    int32_t result = HTS_BL_RESULT_NONE;
    QList<QUrl> sites;
    QList<QNetworkCookie> cookies;
    QString userAgent;
    QUrl finalUrl;

    /// Did the user press Done? HTTraQt keeps no other harvest.
    bool done() const
    {
        return result == HTS_BL_RESULT_DONE_BUTTON;
    }
    /// Returns the login to write for URL, still unnamed: the sites, then one https host per cookie domain.
    LoginBundle login(const QString &url) const;
};

/// What the host asks a login window for.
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

/// The host side of the browser login API: it picks a backend and runs its windows by the spec's rules.
/// Every request callback runs from a posted event, never inside the backend's callback, so it may open dialogs.
/// Profile teardown waits on a re-arming timer until no window, no pumping call and no modal dialog is left.
class BrowserLoginHost : public QObject
{
        Q_OBJECT

    public:
        explicit BrowserLoginHost(QObject *parent = nullptr);
        /// Unloads a loaded library. Call finish() first.
        ~BrowserLoginHost() override;

        /// Uses the library at LIBRARY when it loads and serves our ABI, else the table INPROCESS gives, if any.
        /// Returns false when neither is usable.
        bool pick(const QString &library, hts_browser_login_get_fn inProcess);
        /// Is a backend picked?
        bool hasBackend() const;
        /// Returns why the last pick() refused the library, or "".
        QString libraryError() const;
        /// Is the backend's browser runtime installed? VERSION, when given, gets its version.
        bool available(QString *version = nullptr) const;

        /// Opens a window and returns its id, or 0 with an HTS_BL_RESULT_* code in RESULT.
        hts_browser_login_id open(const LoginWindowRequest &request, int32_t *result = nullptr);
        /// Asks window ID to end with MODE (HTS_BL_CLOSE_*). It ends later, through onFinished.
        void close(hts_browser_login_id id, int32_t mode);
        /// Is window ID still open?
        bool isOpen(hts_browser_login_id id) const;
        /// Returns the cookies PROJECT's profile holds, or none when the backend cannot read them now.
        QList<QNetworkCookie> cookies(const QString &project);
        /// Closes PROJECT's windows, then drops its profile once they have ended.
        void forget(const QString &project);
        /// Closes every window and drops every profile used, then unloads the backend.
        /// Runs the event loop for at most MAXMS. Returns false when it timed out. Never call it from a callback.
        bool finish(int maxMs);

        /// Is a callback of the backend running? The backend refuses pumping calls then.
        bool inCallback() const
        {
            return callbackDepth > 0;
        }

    private:
        struct Session;

        static int32_t HTS_BL_CALL onCookie(void *ctx, const hts_browser_login_cookie *cookie);
        static int32_t HTS_BL_CALL onPage(void *ctx, const char *site);
        static void HTS_BL_CALL onInfo(void *ctx, const char *key, const char *value);
        static void HTS_BL_CALL onHelp(void *ctx, hts_browser_login_id id);
        static void HTS_BL_CALL onClear(void *ctx, hts_browser_login_id id,
                                        const hts_browser_login_cookie *const *cookies, size_t count);
        static void HTS_BL_CALL onFinished(void *ctx, hts_browser_login_id id, int32_t result);

        /// Runs F later, outside the backend's callback, then disables a Win32 parent again if a window is still on it.
        void post(Session *s, std::function<void()> f);
        /// Is a teardown blocked: a window to wait for, a pumping call, or a modal dialog?
        bool teardownBlocked(const QSet<QString> &profiles, bool all) const;
        /// One teardown tick: closes the windows again, then forgets the pending profiles once nothing blocks.
        void tick();
        void unload();
        /// Closes the windows on PROFILE, then drops it once they have ended.
        void forgetProfile(const QString &profile);

        const hts_browser_login_api *api = nullptr;
        QLibrary *library = nullptr;
        int privateProfiles = 0;
        QString loadError;
        QMap<hts_browser_login_id, Session *> sessions;
        QSet<QString> usedProfiles;
        QSet<QString> pendingForget;
        bool finishing = false;
        bool finished = false;
        int callbackDepth = 0;
        int pumping = 0;
        QTimer *teardown;
};

#endif
