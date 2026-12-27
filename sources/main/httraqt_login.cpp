/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2017 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; may be distributed and/or modified under the  *
 * terms of the GNU General Public License version 3 as published by the   *
 * Free Software Foundation and appearing in the file LICENSE_GPLv3        *
 * included in the packaging of this file.                                 *
 *                                                                         *
 * This program is distributed in the hope that it will be useful,         *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of          *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           *
 * GNU General Public License for more details.                            *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <QApplication>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QMetaObject>
#include <QSettings>
#include "includes/httraqt.h"
#include "includes/attention.h"
#include "includes/resourcedirs.h"
#include "includes/httraqt_internal.h"
#include "includes/cookiesjar.h"
#include "includes/loginbackend.h"
#include "includes/translator.h"
#include "includes/projectfiles.h"
#include "includes/OptionsTab.h"
#include "includes/wini.h"


void HTTraQt::prepareCookiesJar()
{
    const std::optional<QString> jar = copyCookiesIntoProject(GetProfile("CookiesFile").toString(), currentProjectDir());
    cookiesJar = jar.value_or(QString());

    if (!jar) {
        MessageBox::exec(this, translate(_WARNING), translate(_COOKIES_FILE_NOT_COPIED), QMessageBox::Warning);
    }
}


void HTTraQt::holdLogin(const LoginBundle &login)
{
    if (!loginsHeldFor(heldLoginsDir, currentProjectDir())) {
        heldLogins.clear();
    }

    heldLoginsDir = currentProjectDir();
    upsertLogin(heldLogins, login);
}


/// Tells the user that each of FILES was not saved.
static void warnNotSaved(HTTraQt *app, const QStringList &files)
{
    for (const QString &f : files) {
        MessageBox::exec(app, app->translate(_ERR), app->translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(f)),
                         QMessageBox::Warning);
    }
}


/// Removes the suffix of bundles NAMES from the addresses saved in the profile FILE. Returns false when it cannot save them.
static bool dropSavedSuffixes(const QString &file, const QSet<QString> &names)
{
    QSettings s(file, WIniFormat);
    QString saved = s.value("CurrentUrl").toString();
    cOptions::profile_decode(saved);
    QString dropped = loginDropBundleSuffixes(saved, names);
    const bool changed = dropped != saved;
    cOptions::profile_code(dropped);

    // Qt caches a value it failed to write, so sync() retries it and reports the failure again.
    if (changed && !prepareSettingsFile(file)) {
        return false;
    }

    if (changed) {
        s.setValue("CurrentUrl", dropped);
    }

    s.sync();
    return s.status() == QSettings::NoError;
}


void HTTraQt::dropBundleSuffixes(const QString &projectDir, const QSet<QString> &files)
{
    QSet<QString> names;

    for (const QString &f : files) {
        // A bundle that could not be deleted still serves its suffix.
        if (!QFileInfo::exists(projectDir + "/" + f)) {
            names.insert(QFileInfo(f).completeBaseName());
        }
    }

    const QString file = projectProfile(projectDir);

    if (loginsHeldFor(currentProjectDir(), projectDir)) {
        OptionsTab *options = optionsTab();
        options->textEdit->setPlainText(loginDropBundleSuffixes(options->textEdit->toPlainText(), names));
        QString url;
        GetProfile("CurrentUrl", url);
        SetProfile("CurrentUrl", loginDropBundleSuffixes(url, names));
    }

    // Only the addresses change, because the open project may hold unsaved options.
    if (!file.isEmpty() && !dropSavedSuffixes(file, names)) {
        warnNotSaved(this, QStringList(file));
    }
}


void HTTraQt::dropProjectLogins(const QString &projectDir)
{
    QStringList keys;
    QSet<QString> held;

    if (loginsHeldFor(heldLoginsDir, projectDir)) {
        for (const LoginBundle &b : heldLogins) {
            keys << loginCookieKeys(b.paste);
            held.insert(b.name + ".hts");
        }

        heldLogins.clear();
        heldLoginsDir.clear();
    }

    if (projectDir.isEmpty()) {
        return;
    }

    QSet<QString> cleared;

    for (const QString &f : loginBundleFiles(projectDir)) {
        QFile bundle(projectDir + "/" + f);
        cleared.insert(f);

        if (bundle.open(QIODevice::ReadOnly)) {
            keys << loginCookieKeys(QString::fromUtf8(bundle.readAll()));
        }
    }

    keys << loginCookieKeys(loginCookiesText(loginHost->cookies(projectDir)));
    keys.removeDuplicates();
    warnNotSaved(this, forgetLoginFiles(projectDir, keys));
    dropBundleSuffixes(projectDir, cleared + held);
}


void HTTraQt::forgetProjectLogin(const QString &projectDir)
{
    dropProjectLogins(projectDir);
    loginHost->forget(projectDir);
}


hts_browser_login_id HTTraQt::openLoginWindow(const QUrl &start,
        const std::function<void(const LoginSessionEnd &)> &onFinished)
{
    const QString why = loginUnavailable();

    if (!why.isEmpty()) {
        MessageBox::exec(this, translate(_ERR), why, QMessageBox::Warning);
        return 0;
    }

    LoginWindowRequest r;
    r.parent = this;
    r.url = start;
    r.project = currentProjectDir();
    r.texts = QStringList({translate(_LOGIN_BROWSER), translate(_LOGIN_GO), translate(_LOGIN_DONE), translate(_LOGIN_CLEAR),
                           translate(_HELP), translate(_LOGIN_TLS_ERROR), translate(_LOGIN_BROWSER_DIED)
                          });
    const QUrl help = helpUrl(helpDirs, helpLoginPage);
    r.onHelp = [this, help]() {
        // The login window asked, and it is the active one, so a "no help" box shows over it.
        openHelp(help, QApplication::activeWindow());
    };
    r.onFinished = onFinished;

    const LoginOpen opened = loginHost->open(r);

    if (opened.id == 0) {
        MessageBox::exec(this, translate(_ERR), opened.result == HTS_BL_RESULT_NO_RUNTIME ? translate(_LOGIN_NO_RUNTIME)
                         : QString(translate(_LOGIN_NOT_OPENED)).replace("%s", QString::number(opened.result)), QMessageBox::Warning);
    }

    return opened.id;
}


bool HTTraQt::hasLoginBackend() const
{
    return loginHost->hasBackend();
}


QString HTTraQt::loginUnavailable()
{
    if (!loginHost->hasBackend()) {
        return QString(translate(_LOGIN_NOT_OPENED)).replace("%s", loginLibraryRefused);
    }

    // The host asks at each use, so a runtime installed meanwhile works without a restart.
    return loginHost->available() ? QString() : translate(_LOGIN_NO_RUNTIME);
}


void HTTraQt::pickLoginBackend(const QString &library, hts_browser_login_get_fn inProcess)
{
    loginHost->pick(library, inProcess, &loginLibraryRefused);

    // Warn only if the library exists, because a missing one is normal.
    if (QFile::exists(library) && !loginLibraryRefused.isEmpty()) {
        qWarning("Browser login: %s not used: %s", qPrintable(library), qPrintable(loginLibraryRefused));
    }

    optionsTab()->updateLoginButton();
}


void HTTraQt::pickDefaultLoginBackend()
{
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    pickLoginBackend(systemLoginLibrary(), &qtBrowserLoginTable);
#else
    pickLoginBackend(systemLoginLibrary(), nullptr);
#endif
}


void HTTraQt::finishLogins()
{
    // Wait past the harvest bound, so a stuck browser cannot hang the exit.
    loginHost->finish(HTS_BL_HARVEST_MAX_MS + 2000);
}


void HTTraQt::buildTopIndex()
{
    httrackp *opt = hts_create_opt();
    hts_log_off(opt);
    hts_buildtopindex(opt, QFile::encodeName(currentWorkDir).constData(), "");
    hts_free_opt(opt);
}


void HTTraQt::writeLoginBundles()
{

    if (heldLogins.isEmpty()) {
        return;
    }

    // The logins belong to the project they were made for, not to whichever one is open now.
    const QString projectDir = currentProjectDir();

    if (!loginsHeldFor(heldLoginsDir, projectDir)) {
        heldLogins.clear();
        heldLoginsDir.clear();
        return;
    }

    hts_init();

    // Like WinHTTrack, write only the logins the crawl will use, and keep the rest for a later save.
    QString url, urllist, refused;
    GetProfile("CurrentUrl", url);
    GetProfile("CurrentURLList", urllist);
    const QList<LoginBundle> logins = takeLoginsInUse(heldLogins, url, urllist, &refused);

    if (!refused.isEmpty()) {
        MessageBox::exec(this, translate(_WARNING), translate(_LOGIN_NOT_SAVED) + " " + refused, QMessageBox::Warning);
        return;
    }

    if (logins.isEmpty()) {
        return;
    }

    // A refused login is dropped after one warning, so the next save does not repeat it.
    const QStringList errors = loginWriteBundles(logins, projectDir);

    for (const QString &e : errors) {
        MessageBox::exec(this, translate(_WARNING), translate(_LOGIN_NOT_SAVED) + " " + e, QMessageBox::Warning);
    }

}


void HTTraQt::updateBundleDir()
{
    bundleDir = loginBundleDir(currentProjectDir());
}


bool HTTraQt::askRelogin(const QUrl &open)
{
    attentionAlert(this, 0);
    return MessageBox::exec(this, translate(_QUEST), translate(_RELOGIN_ASK) + "\n\n" + loginSafeUrl(open),
                            QMessageBox::Question) == QMessageBox::Yes;
}


bool HTTraQt::postRelogin(const ReloginRequest &request)
{
    const ReloginPost posted = reloginQueue.post(request);

    if (posted == ReloginPost::Queued) {
        QMetaObject::invokeMethod(this, [this]() {
            if (!reloginQueue.busy()) {
                nextRelogin();
            }
        }, Qt::QueuedConnection);
    }

    return posted != ReloginPost::Refused;
}


void HTTraQt::nextRelogin()
{
    const std::optional<ReloginRequest> next = reloginQueue.next(pauseOptAct->isChecked());

    if (!next) {
        return;
    }

    const ReloginRequest request = *next;
    const QByteArray bundle = request.bundle.toUtf8();
    const int generation = reloginGeneration;
    hts_log_print(global_opt, LOG_NOTICE, "Login wall for bundle %s at %s. Asking for a new login.",
                  bundle.constData(), loginSafeUrl(request.open).toUtf8().constData());

    const bool yes = askRelogin(request.open);

    // A stop or the end of the mirror while the question was open has dropped this login wall.
    if (generation != reloginGeneration) {
        return;
    }

    if (!yes) {
        hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s declined. The crawl goes on.", bundle.constData());
        nextRelogin();
        return;
    }

    reloginWindow = openLoginWindow(request.open, [this, request, bundle, generation](const LoginSessionEnd & end) {
        if (generation != reloginGeneration) {
            return;
        }

        reloginWindow = 0;

        if (!end.done()) {
            hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s cancelled. The crawl goes on.",
                          bundle.constData());
            nextRelogin();
            return;
        }

        rewriteRelogin(request, end.bundle(request.start));
    });

    // The error box runs the event loop, so the mirror may have ended meanwhile.
    if (reloginWindow == 0 && generation == reloginGeneration) {
        hts_log_print(global_opt, LOG_NOTICE, "No browser for bundle %s. The crawl goes on.", bundle.constData());
        nextRelogin();
    }
}


/// Returns how many bundle reloads the engine has finished on OPT.
static unsigned int reloadsDone(httrackp *opt)
{
    unsigned int done = 0;
    const bool lastLoaded = hts_reload_status(opt, &done, nullptr, 0);
    (void) lastLoaded;
    return done;
}


void HTTraQt::rewriteRelogin(const ReloginRequest &request, const LoginBundle &login)
{
    const QByteArray bundle = request.bundle.toUtf8();
    // A merge carries no old cookie, so a login without one would sign the crawl out.
    const LoginBundleResult check = loginBundleCheck(login);

    if (check.cookies == 0) {
        if (check.ok && check.dropped > 0) {
            hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s: the engine read none of its %d cookies. "
                          "The old login stays.", bundle.constData(), check.dropped);
        } else if (check.ok) {
            hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s has no cookie. The old login stays.",
                          bundle.constData());
        } else {
            hts_log_print(global_opt, LOG_WARNING, "New login for bundle %s refused (%s). The old login stays.",
                          bundle.constData(), check.error.toUtf8().constData());
        }

        nextRelogin();
        return;
    }

    const LoginBundleResult r = loginRewriteBundle(login, request.login, bundleDir, request.bundle);

    if (!r.ok) {
        hts_log_print(global_opt, LOG_WARNING, "New login for bundle %s not saved: %s", bundle.constData(),
                      r.error.toUtf8().constData());
        nextRelogin();
        return;
    }

    if (!r.note.isEmpty()) {
        hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s: %s", bundle.constData(),
                      r.note.toUtf8().constData());
    }

    const unsigned int before = reloadsDone(global_opt);

    if (hts_reload_bundles(global_opt) != HTS_LIVE_OK) {
        hts_log_print(global_opt, LOG_WARNING, "New login for bundle %s saved, but the crawl could not reload it.",
                      bundle.constData());
        nextRelogin();
        return;
    }

    const int generation = reloginGeneration;
    reloginTimer = waitForReload(this, before, [this, generation](unsigned int *done, QString *why) {
        char text[256] = "";
        const bool loaded = generation == reloginGeneration && hts_reload_status(global_opt, done, text, sizeof(text));
        *why = QString::fromUtf8(text);
        return loaded;
    }, [this, bundle, generation](ReloadEnd end, const QString &why) {
        if (generation != reloginGeneration) {
            return;
        }

        reloginTimer = nullptr;

        if (end == ReloadEnd::Loaded) {
            hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s loaded. The crawl resumes.", bundle.constData());
        } else if (end == ReloadEnd::Failed) {
            hts_log_print(global_opt, LOG_WARNING, "New login for bundle %s did not load (%s). The crawl resumes anyway.",
                          bundle.constData(), why.toUtf8().constData());
        } else {
            hts_log_print(global_opt, LOG_WARNING,
                          "New login for bundle %s not applied after %d seconds. The crawl resumes anyway.",
                          bundle.constData(), reloginReloadWaitMs / 1000);
        }

        nextRelogin();
    });
}


void HTTraQt::abortRelogin()
{
    reloginGeneration++;

    if (reloginTimer != nullptr) {
        reloginTimer->stop();
        reloginTimer->deleteLater();
        reloginTimer = nullptr;
    }

    if (reloginWindow != 0) {
        loginHost->close(reloginWindow, HTS_BL_CLOSE_DISCARD);
        reloginWindow = 0;
    }

    reloginQueue.close(pauseOptAct->isChecked());
}
