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

#include <utility>
#include <QtGui>
#include <QSystemTrayIcon>
#include <QApplication>
#include <QMenu>
#include <QDir>
#include <QItemSelectionModel>
#include <QFileDialog>
#include <QIcon>
#include <QTreeView>
// #include <QSound>


#include <QSessionManager>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exception>
#include <memory>
#include <assert.h>

//
// #include "htinterface.h"
// #include "htsstrings.h"

#include "includes/cookiesjar.h"
#include "includes/translator.h"

#include "includes/httraqt.h"
#include "includes/options.h"
#include "includes/scanrules.h"
#include "version.h"
#include "includes/attention.h"
#include "includes/wini.h"
#include "includes/usersettings.h"

#include "ui_mainForm.h"

#include "includes/buttonPanel.h"
#include "../options/includes/OptionsDialog.h"
#include "includes/AboutDialog.h"
#include "includes/NewProjTab.h"
#include "includes/OptionsTab.h"
#include "includes/StartTab.h"
#include "includes/ConfirmTab.h"
#include "includes/ProgressTab.h"
#include "includes/TransferDialog.h"
#include "includes/FinalTab.h"
#include "includes/stoprequest.h"
#include "includes/addurls.h"
#include "includes/mirrorend.h"
#include "includes/keepawake.h"
#include "includes/resourcedirs.h"
#include "includes/LogDialog.h"
#include "includes/mnemonic.h"
#include "includes/projectfiles.h"
#include "includes/engineinfo.h"
#include "includes/LinkDialog.h"
#include "includes/fitscreen.h"
#include "includes/qtcatalog.h"
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
#include "includes/browserlogin.h"
#endif


class OptionsDialog;

class ProgressTab;


HTTraQt* mainWidget;

static const QSettings::Format WIniFormat = QSettings:: registerFormat ("ini", readWIniFile, writeWIniFile);

using namespace std;


int MessageBox::exec(QWidget *parent, const QString &title, const QString &text, QMessageBox::Icon icon)
{
    QMessageBox msgBox(parent);
    msgBox.setIcon(icon);
    msgBox.setWindowTitle(title);
    msgBox.setText(text);

    if (icon == QMessageBox::Question) {
        msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        msgBox.button(QMessageBox::Yes)->setText(translate(_YES));
        msgBox.button(QMessageBox::No)->setText(translate(_NO));
    } else {
        msgBox.setStandardButtons(QMessageBox::Yes);
        msgBox.button(QMessageBox::Yes)->setText(translate(_OK));
    }

    return msgBox.exec();
}


void MessageBox::execWords(QWidget *parent, const QString &title, const QString &text, const QString &words)
{
    wordsBox(parent, title, QStyle::SP_MessageBoxCritical, text.section("%1", 0, 0).trimmed(), words, text.section("%1", 1).trimmed());
}


bool MessageBox::askWords(QWidget *parent, const QString &title, const QString &above, const QString &words, const QString &below)
{
    return wordsBox(parent, title, QStyle::SP_MessageBoxQuestion, above, words, below) == QDialog::Accepted;
}


int MessageBox::wordsBox(QWidget *parent, const QString &title, QStyle::StandardPixmap iconId, const QString &aboveText,
                         const QString &words, const QString &belowText)
{
    QDialog box(parent);
    box.setWindowTitle(title);
    QGridLayout *grid = new QGridLayout(&box);

    QLabel *icon = new QLabel;
    const int iconSize = box.style()->pixelMetric(QStyle::PM_MessageBoxIconSize, nullptr, &box);
    icon->setPixmap(box.style()->standardIcon(iconId, nullptr, &box).pixmap(iconSize));
    grid->addWidget(icon, 0, 0, 3, 1, Qt::AlignTop);

    QLabel *above = new QLabel(aboveText);
    QLabel *below = new QLabel(belowText);
    above->setObjectName("wordsAbove");
    below->setObjectName("wordsBelow");

    for (QLabel *l : {above, below}) {
        l->setTextFormat(Qt::PlainText);
        l->setWordWrap(true);
    }

    // the list scrolls, so the text and the buttons stay on screen
    QPlainTextEdit *list = new QPlainTextEdit(words);
    list->setObjectName("wordList");
    list->setReadOnly(true);

    QDialogButtonBox *buttons;

    if (iconId == QStyle::SP_MessageBoxQuestion) {
        buttons = new QDialogButtonBox(QDialogButtonBox::Yes | QDialogButtonBox::No);
        buttons->button(QDialogButtonBox::Yes)->setText(translate(_YES));
        buttons->button(QDialogButtonBox::No)->setText(translate(_NO));
    } else {
        buttons = new QDialogButtonBox(QDialogButtonBox::Ok);
        buttons->button(QDialogButtonBox::Ok)->setText(translate(_OK));
    }

    QObject::connect(buttons, &QDialogButtonBox::accepted, &box, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &box, &QDialog::reject);

    grid->addWidget(above, 0, 1);
    grid->addWidget(list, 1, 1);
    grid->addWidget(below, 2, 1);
    grid->addWidget(buttons, 3, 0, 1, 2);
    return box.exec();
}


void MyThread::run()
{
    httraq_main();
}


QVariant DirModel::headerData ( int section, Qt::Orientation orientation, int role ) const
{
    if (orientation == Qt::Horizontal) {
        if (role != Qt::DisplayRole) {
            return QVariant();
        }

        switch (section) {
            case 0:
                return mainWidget->currentWorkDir;

            default:
                return QVariant();
        }
    }

    return QVariant();
}


void HTTraQt::prepareCookiesJar()
{
    const std::optional<QString> jar = copyCookiesIntoProject(GetProfile("CookiesFile").toString(), currentProjectDir());
    cookiesJar = jar.value_or(QString());

    if (!jar) {
        MessageBox::exec(this, translate(_WARNING), translate(_COOKIES_FILE_NOT_COPIED), QMessageBox::Warning);
    }
}


QString HTTraQt::currentProjectDir() const
{
    return currentProject.isEmpty() ? QString() : currentWorkDir + "/" + currentProject;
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


bool HTTraQt::confirmListSuffixDrop(const QString &file)
{
    const QString shown = QDir::toNativeSeparators(file);

    // Another project may share the file.
    if (MessageBox::exec(this, translate(_QUEST), translate(_LOGIN_LIST_ASK).arg(shown), QMessageBox::Question)
            == QMessageBox::Yes) {
        return true;
    }

    MessageBox::exec(this, translate(_WARNING), translate(_LOGIN_LIST_KEPT).arg(shown), QMessageBox::Warning);
    return false;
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


void HTTraQt::dropBundleSuffixes(const QString &projectDir, const QSet<QString> &files, bool withList)
{
    QSet<QString> names;

    for (const QString &f : files) {
        // A bundle that could not be deleted still serves its suffix.
        if (!QFileInfo::exists(projectDir + "/" + f)) {
            names.insert(QFileInfo(f).completeBaseName());
        }
    }

    const QString file = projectProfile(projectDir);
    QString list;

    if (loginsHeldFor(currentProjectDir(), projectDir)) {
        OptionsTab *options = static_cast<OptionsTab*>(widgets[2]);
        options->textEdit->setPlainText(loginDropBundleSuffixes(options->textEdit->toPlainText(), names));
        QString url;
        GetProfile("CurrentUrl", url);
        SetProfile("CurrentUrl", loginDropBundleSuffixes(url, names));
        // The next mirror takes the list file from the options page, which saves it only on Next.
        list = options->urlListFile();
    } else if (!file.isEmpty()) {
        list = profileValue(projectDir, "CurrentURLList").trimmed();
    }

    // Only the addresses change, because the open project may hold unsaved options.
    if (!file.isEmpty() && !dropSavedSuffixes(file, names)) {
        warnNotSaved(this, QStringList(file));
    }

    // The engine also reads the list file, and asking last leaves the profile saved if the app dies during the question.
    if (withList && !list.isEmpty() && listHasBundleSuffixes(list, names) && confirmListSuffixDrop(list)
            && !dropListBundleSuffixes(list, names)) {
        warnNotSaved(this, QStringList(list));
    }
}


void HTTraQt::dropProjectLogins(const QString &projectDir, bool withList, bool keepWalls)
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

#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    keys << loginCookieKeys(loginCookiesText(loginProfileCookies(this, projectDir)));
#endif
    keys.removeDuplicates();

    // The running mirror reads its bundles and its cookies, so they go when it ends.
    if (global_opt != NULL && loginsHeldFor(currentProjectDir(), projectDir)) {
        loginFilesToDrop = projectDir;
        cookiesToDrop << keys;
        bundlesToDrop.unite(cleared);

        // As in WinHTTrack, Clear in the re-login window keeps it open and the crawl paused.
        if (!keepWalls) {
            abortRelogin();
        }
    } else {
        warnNotSaved(this, forgetLoginFiles(projectDir, keys, nullptr));
        dropBundleSuffixes(projectDir, cleared + held, withList);
    }
}


void HTTraQt::forgetProjectLogin(const QString &projectDir)
{
    // The project goes away, and another project sharing its list file still has its own bundle.
    dropProjectLogins(projectDir, false);
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    forgetLoginProfile(this, projectDir);
#endif
}


#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
BrowserLoginWindow *HTTraQt::newLoginWindow(const QUrl &start)
{
    BrowserLoginWindow *win = new BrowserLoginWindow(start, translate(_LOGIN_BROWSER), translate(_LOGIN_DONE),
            translate(_LOGIN_TLS_ERROR), translate(_LOGIN_BROWSER_DIED), translate(_HELP),
            helpUrl(helpDirs, helpLoginPage), translate(_LOGIN_GO), translate(_LOGIN_CLEAR),
            currentProjectDir(), this);
    win->setAttribute(Qt::WA_DeleteOnClose);
    // The window then deletes the project's profile itself.
    connect(win, &BrowserLoginWindow::cleared, this, [this, win](const QString & dir) {
        dropProjectLogins(dir, true, win == reloginWindow);
    });
    connect(win, &BrowserLoginWindow::helpRequested, win, [this, win](const QUrl & url) {
        openHelp(url, win);
    });
    return win;
}
#endif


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


#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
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

    BrowserLoginWindow *win = newLoginWindow(request.open);
    reloginWindow = win;

    connect(win, &QDialog::finished, this, [this, win, request, bundle, generation](int result) {
        if (generation != reloginGeneration) {
            return;
        }

        if (result != QDialog::Accepted) {
            hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s cancelled. The crawl goes on.",
                          bundle.constData());
            nextRelogin();
            return;
        }

        rewriteRelogin(request, win->login(request.start));
    });

    win->open();
}


void HTTraQt::bundlesReloaded()
{
    // The engine reloads every bundle on disk, or none.
    bundlesUnapplied.clear();
}


/// Returns how many bundle reloads the engine has finished on OPT.
static unsigned int reloadsDone(httrackp *opt)
{
    unsigned int done = 0;
    const bool lastLoaded = hts_reload_status(opt, &done, NULL, 0);
    (void) lastLoaded;
    return done;
}


void HTTraQt::rewriteRelogin(const ReloginRequest &request, const LoginBundle &login)
{
    const QByteArray bundle = request.bundle.toUtf8();
    const QString file = request.bundle + ".hts";
    const QSet<QString> cleared = loginBundleNamesFor(bundlesToDrop, file);
    const bool fresh = !cleared.isEmpty();

    // After Clear, Done writes the bundle anew as outside a mirror, and a login with no cookie is a Cancel.
    if (fresh) {
        const LoginBundleResult check = loginBundleCheck(login);

        if (!check.ok || check.cookies == 0) {
            hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s %s. The crawl goes on.", bundle.constData(),
                          check.ok ? "holds no cookie" : ("not saved: " + check.error).toUtf8().constData());
            nextRelogin();
            return;
        }
    }

    const LoginBundleResult r = loginRewriteBundle(login, request.login, bundleDir, request.bundle, !fresh);

    if (!r.ok) {
        hts_log_print(global_opt, LOG_WARNING, "New login for bundle %s not saved: %s", bundle.constData(),
                      r.error.toUtf8().constData());
        nextRelogin();
        return;
    }

    // A Clear made before this login no longer deletes its bundle.
    bundlesToDrop.subtract(cleared);
    bundlesUnapplied.insert(file);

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

        reloginTimer = NULL;

        if (end == ReloadEnd::Loaded) {
            bundlesReloaded();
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
#endif


void HTTraQt::abortRelogin()
{
    reloginGeneration++;

    if (reloginTimer != NULL) {
        reloginTimer->stop();
        reloginTimer->deleteLater();
        reloginTimer = NULL;
    }

    if (reloginWindow) {
        reloginWindow->close();
    }

    reloginQueue.close(pauseOptAct->isChecked());
}


void HTTraQt::launch()
{
    // A mirror that ended on its own may have left Pause ticked.
    pauseOptAct->setChecked(false);
    pauseHeld = false;
    writeLoginBundles();
    updateBundleDir();
    reloginQueue.open();
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    reloginOn = !bundleDir.isEmpty() && hts_has_feature("challenge-hook") && hts_has_feature("live-login")
                && hts_has_feature("bundle-login") && hts_has_feature("challenge-target");
#endif
    m_todo = (static_cast<OptionsTab*>(widgets[2]))->comboAction->currentIndex();

    prepareCookiesJar();
    cmdOpt = cmdArgumentsOptions(m_todo);
    liveApplied = liveOptionArgs();

    initSInfo();

    // -#u makes the engine wait until this time of day before it starts.
    cmdOpt += static_cast<ConfirmTab*>(widgets[3])->scheduleArgument();

    termine = false;
    soft_term_requested = 0;
    termine_requested = false;

    // Only the GUI thread creates and frees global_opt, so its timers never see a freed one.
    hts_init();
    global_opt = hts_create_opt();

    ProgressTab *progress = static_cast<ProgressTab*>(widgets[4]);
    progress->moveLogPages((static_cast<FinalTab*>(widgets[5]))->logTabs, progress->tabWidget);
    progress->clearLog();
    engineLog.resetFailedSummary();
    installEngineLogHooks(global_opt, &engineLog);

    timerProgressUpdate->start(100); // WinHTTrack's refresh rate

    timerDirRefresh->start(10000); // ones per 10 seconds


    mth = new MyThread;

    connect(mth, SIGNAL(finished ()), this, SLOT(threadFinished()));

    keepAwakeStart();
    mth->start();
}


void HTTraQt::refreshDirModel()
{
    dModel.setRootPath(currentWorkDir);
}


// Enables @p menu's title when at least one of its items is enabled.
static void enableByItems(QMenu *menu)
{
    bool any = false;

    for (const QAction *act : menu->actions()) {
        any = any || (!act->isSeparator() && act->isEnabled());
    }

    menu->setEnabled(any);
}


HTTraQt::HTTraQt(QWidget* parent, Qt::WindowFlags flags)
    : QMainWindow(parent, flags), reloginQueue([this](bool paused) {
    if (global_opt != NULL) {
        hts_setpause(global_opt, paused ? 1 : 0);
    }
})
{
    setupUi(this);
    setAcceptDrops(true); // Qt 6.4's QMainWindow refuses drops by default

    mainWidget = this;

    currentAppDir = qApp->applicationDirPath();

    currentLang = "English";


    mth = NULL;

    readGUISettings();

    // QIcon picks the @2x file on a HiDPI screen, QPixmap does not.
    mainpix = QPixmap(QIcon(":/icons/httrack-banner.png").pixmap(QSize(280, 70), qApp->devicePixelRatio()));

    // The 16 to 24 px files are hinted by hand, so each size gets its own file.
    QIcon icon;

    for (int size : {16, 20, 24, 32, 48, 64, 128, 256}) {
        icon.addFile(QString(":/icons/httrack-%1.png").arg(size), QSize(size, size));
    }

    setWindowIcon(icon);

    if (!helpUrl(helpDirs, helpContentsPage).isLocalFile()) {
        qWarning("httraqt: no local help pages found");
    }

    if (readLangDir() == false) {
        qWarning("httraqt: no language catalog found, using the built-in English");
    }

    currentTab = 0;

    buttonsWidget = new buttonPanel(this);
    gridLayoutB->addWidget(buttonsWidget);

    widgets[0] = new StartTab(this);
    gridLayoutM->addWidget(widgets[0]);

    widgets[1] = new NewProjTab(this);
    gridLayoutM->addWidget(widgets[1]);

    widgets[2] = new OptionsTab(this);
    gridLayoutM->addWidget(widgets[2]);

    widgets[3] = new ConfirmTab(this);
    gridLayoutM->addWidget(widgets[3]);

    widgets[4] = new ProgressTab(this);
    gridLayoutM->addWidget(widgets[4]);

    widgets[5] = new FinalTab(this);
    gridLayoutM->addWidget(widgets[5]);

    // The cap keeps the splitter from giving the buttons spare room, but must not cut a large font.
    groupButtons->setMaximumHeight(qMax(groupButtons->maximumHeight(), groupButtons->sizeHint().height()));
    pagesScroll = wrapInScrollArea(groupMain);
    // Width the window gains or frees goes to the page, so the project tree keeps its width.
    splitter_2->setStretchFactor(0, 0);
    splitter_2->setStretchFactor(1, 1);

    timerProgressUpdate = new QTimer(this);
    timerDirRefresh =  new QTimer(this);

    connect(timerProgressUpdate, SIGNAL(timeout()), widgets[4], SLOT(update()));
    connect(timerDirRefresh, SIGNAL(timeout()), this, SLOT(refreshDirModel()));

    // A log-off or shutdown stops the mirror, so that the engine marks it as interrupted.
    connect(qApp, &QGuiApplication::commitDataRequest, this, &HTTraQt::sessionEnding);

    termine = false;
    soft_term_requested = 0;

    dModel.setReadOnly(true);

    dirView->setModel(&dModel);

    setCentralWidget(centralwidget);

    dirView->setColumnHidden(1, true);
    dirView->setColumnHidden(2, true);
    dirView->setColumnHidden(3, true);
    dirView->setAnimated(false);
    dirView->setIndentation(20);
    dirView->setSortingEnabled(true);
    connect(dirView, &QTreeView::doubleClicked, this, &HTTraQt::openTreeItem);
    connect(dirView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex &current) {
        if (current.isValid()) {
            statusBar()->showMessage(QDir::toNativeSeparators(dModel.filePath(current)));
        } else {
            statusBar()->clearMessage();
        }
    });

    // The default Accept-Language follows the UI language, so pick it before loading the options.
    const bool langLoaded = getLangTable();

    initOptions();

    readSettings(true); // global settings

    createActions();

    // WinHTTrack greys the Mirror and Log titles while none of their items can be used.
    for (QMenu *menu : {menuMirror, menuLog}) {
        for (QAction *act : menu->actions()) {
            connect(act, &QAction::changed, menu, [menu] {
                enableByItems(menu);
            });
        }

        enableByItems(menu);
    }

    createStatusBar();

    createTrayIcon();

    // Without catalogs the built-in English is expected, so only a failed catalog load is an error.
    if (!langLoaded && !catalogs.isEmpty()) {
        MessageBox::exec(this, translate(_ERR),
                         "Can't open language file!\nDefault GUI language is english", QMessageBox::Critical);

        currentLang = "English";
        selectedLang = "en";
    }

    for (QVector<QAction*>::iterator itL = actLangSelect.begin(); itL != actLangSelect.end(); ++itL) {
        if ((*itL)->data().toString() == currentLang) {
            (*itL)->setChecked(true);
            break;
        }
    }

    setLangGUI();

    activatePage(0);
}


void HTTraQt::clearStatsBuffer(void)
{
    // SInfo.refresh
    for (int i = 0; i < NStatsBuffer; i++) {
        StatsBuffer[i].strStatus = ""; // etat
        StatsBuffer[i].name = "";  // nom
        StatsBuffer[i].file = "";  // fichier
        StatsBuffer[i].slot = -1;
        StatsBuffer[i].id = 0;
        StatsBuffer[i].size = 0;
        StatsBuffer[i].sizeTotal = 0;
        StatsBuffer[i].details = "";
    }
}


void HTTraQt::threadFinished(void)
{
    const MirrorEnd end = readMirrorEnd(global_opt);
    const QString message = readMirrorError(global_opt);
    const QString reason = readMirrorReason(global_opt);
    keepAwakeStop();
    abortRelogin();

    // Cancel the options dialog like WinHTTrack does, because its OK can no longer reach the mirror.
    if (optionsWindow && optionsWindow->isVisible()) {
        optionsWindow->reject();
    }

    // WinHTTrack closes the transfer details when the mirror ends.
    for (TransferDialog *transfer : findChildren<TransferDialog *>()) {
        transfer->close();
    }

    // The last poll can be one tick old, and the end page needs the final error count.
    mutex.lock();
    pollEngine();
    mutex.unlock();

    if (global_opt != NULL) {
        hts_free_opt(global_opt);
        global_opt = NULL;
    }

    // As in WinHTTrack, the title says how the mirror ended.
    showEndTitle(end);

    // The final page keeps the log in view once the mirror is over.
    ProgressTab *progress = static_cast<ProgressTab*>(widgets[4]);
    progress->showLog();
    progress->moveLogPages(progress->tabWidget, (static_cast<FinalTab*>(widgets[5]))->logTabs);

    (static_cast<FinalTab*>(widgets[5]))->showEndState(end, message, reason);

    // WinHTTrack brings a window hidden in the tray back, but leaves a minimized one alone.
    if (isHidden()) {
        restoreWindow();
    }

    notifyMirrorEnd();
    buttonsWidget->onNext(); // to log page
    onEndMirror();

    timerProgressUpdate->stop();
    timerDirRefresh->stop();

    /* Aborted mirror or finished? */
    // The lock makes the next run preselect "Continue interrupted download", so losing it is only a warning.
    if (!markInterrupted(currentProjectDir(), mirrorEndResumable(end))) {
        qWarning() << "cannot write the interrupted.lock of" << currentProjectDir();
    }

    // Clear login asks its questions after the mirror's state is saved, because the app may be killed during one.
    if (!loginFilesToDrop.isEmpty()) {
        const QStringList failed = forgetLoginFiles(loginFilesToDrop, cookiesToDrop, &bundlesToDrop, bundlesUnapplied);
        dropBundleSuffixes(loginFilesToDrop, bundlesToDrop);
        loginFilesToDrop.clear();
        cookiesToDrop.clear();
        bundlesToDrop.clear();
        warnNotSaved(this, failed);
    }

    bundlesUnapplied.clear();

    delete mth;
    mth = NULL;

    if (quitConfirmed) {
        qApp->quit();
    }
}



void HTTraQt::switchPane()
{
    QWidget *focused = focusWidget();

    if (focused != dirView) {
        dirView->setFocus(Qt::ShortcutFocusReason);
        return;
    }

    QWidget *page = widgets[currentTab];

    for (QWidget *w = page->nextInFocusChain(); w != page; w = w->nextInFocusChain()) {
        if (page->isAncestorOf(w) && w->isVisible() && w->isEnabled() && (w->focusPolicy() & Qt::TabFocus)) {
            w->setFocus(Qt::ShortcutFocusReason);
            return;
        }
    }

    buttonsWidget->nextButton->setFocus(Qt::ShortcutFocusReason);
}


// true if new project
bool HTTraQt::rebuildWorkDirView()
{
    bool newProj = false;

    if (currentWorkDir.length() == 0) {
        readSettings(true);
    }

    QDir wDir(currentWorkDir);

    if (wDir.exists() == false) {
        wDir.mkpath(currentWorkDir);
        newProj = true;
    }

    dirView->reset();
    statusBar()->clearMessage();
    dirView->setRootIndex(dModel.index(currentWorkDir));
    dModel.setRootPath(currentWorkDir);

    // something in hts-cache?
    if (checkContinue(false) == false) {
        newProj = true;
    }

    return newProj;
}


void HTTraQt::initSInfo()
{
    SInfo.refresh = 0;
    SInfo.stat_bytes = 0;
    SInfo.stat_time = 0;
    SInfo.lien_n = 0;
    SInfo.lien_tot = 0;
    SInfo.stat_nsocket = 0;
    SInfo.rate = 0;
    SInfo.irate = 0;
    SInfo.ft = 0;
    SInfo.stat_written = 0;
    SInfo.stat_updated = 0;
    SInfo.stat_errors = 0;
    SInfo.stat_back = 0;
}


// Can the mirror be continued?
bool HTTraQt::checkContinue(bool msg)
{
    const QString projectDir = currentWorkDir + "/" + currentProject;

    if (hasMirrorCache(projectDir, "new") || hasMirrorCache(projectDir, "old")) {
        return true;
    }

    if ( msg == true) {
        MessageBox::exec(this, translate(_ERR), translate(_CANTFIND), QMessageBox::Critical);
    }

    return false;
}



void HTTraQt::onEndMirror()
{
    QStringList ext = (QStringList() << "zip" << "dat" << "ndx");
    QString oldName, oldShort;
    QString newName, newShort;
    long int oldSize = -1;
    long int newSize = -1;

    QString projectDir;
    projectDir =  currentWorkDir + "/" + currentProject + "/";

    for (QStringList::iterator iExt = ext.begin(); iExt != ext.end(); ++iExt) {
        QFile oldF;
        QFile newF;
        oldName = projectDir + "hts-cache/old." + (*iExt);
        oldShort = "old."  + (*iExt);
        newName = projectDir + "hts-cache/new." + (*iExt);
        newShort = "new."  + (*iExt);

        oldF.setFileName (oldName);
        newF.setFileName (newName);

        if (oldF.exists() == true && newF.exists() == true ) {
            oldSize = oldF.size();
            newSize = newF.size();
        }

        if (oldSize > 0 && newSize > 0) {
            break;
        }
    }

    if (oldSize == -1) { // nothing to overwrite, project was new
        return;
    }

    if (newSize == -1) {
        MessageBox::exec(this, translate(_ERR), translate(_MIRROR_ERR), QMessageBox::Warning);

        return; // nothing was found
    }
}

void HTTraQt::createActions()
{
    QAction *stepHelpAct = new QAction(this);
    stepHelpAct->setShortcut(QKeySequence(Qt::Key_F1)); // as in WinHTTrack, on macOS too
    connect(stepHelpAct, &QAction::triggered, buttonsWidget, &buttonPanel::onHelp);
    addAction(stepHelpAct);

    // Set the keys here, because a catalog may omit "\tCtrl+N".
    newProjAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    openProjAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_O));
    connect(newProjAct, SIGNAL(triggered()), this, SLOT(newProject()));

    connect(openProjAct, SIGNAL(triggered()), this, SLOT(openProject()));

    connect(delProjAct, SIGNAL(triggered()), this, SLOT(deleteProject()));


    browseAct->setShortcut ( tr ( "Ctrl+B" ) );
    connect(browseAct, SIGNAL(triggered()), this, SLOT(browseSites()));

    loadDefOptAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L)); // WinHTTrack's accelerators
    connect(loadDefOptAct, SIGNAL(triggered()), this, SLOT(loadDefaultOptions()));

    // As in WinHTTrack, F6 and Shift+F6 both go to the other pane, because there are two.
    QAction *paneAct = new QAction(this);
    paneAct->setShortcuts({QKeySequence(Qt::Key_F6), QKeySequence(Qt::SHIFT | Qt::Key_F6)});
    addAction(paneAct);
    connect(paneAct, &QAction::triggered, this, &HTTraQt::switchPane);

    connect(saveOptAct, SIGNAL(triggered()), this, SLOT(saveDefaultOptions()));

    connect(resetOptToDefAct, SIGNAL(triggered()), this, SLOT(resetToDefault()));

    connect(endNoticeAct, &QAction::toggled, this, [](bool on) {
        userSettings().setValue("EndNotice", on);
    });

    connect(loadOptAct, SIGNAL(triggered()), this, SLOT(loadOptionsFromFile()));

    recentMenu = new QMenu(this);
    menuFile->insertMenu(exitAct, recentMenu);
    menuFile->insertSeparator(exitAct);
    connect(recentMenu, SIGNAL(triggered(QAction*)), this, SLOT(openRecent(QAction*)));
    rebuildRecentMenu();

    connect(exitAct, SIGNAL(triggered()), this, SLOT(quit()));

    connect(saveOptAsAct, SIGNAL(triggered()), this, SLOT(saveOptionsAs()));

#ifndef Q_OS_MACOS
    modifyOptAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M)); // Cmd+M is Minimize on macOS
#endif
    connect(modifyOptAct, SIGNAL(triggered()), this, SLOT(modifyOptions()));

    connect(pauseOptAct, SIGNAL(triggered()), this, SLOT(pauseTransfer()));

    connect(viewLogAct, SIGNAL(triggered()), this, SLOT(viewLog()));

    connect(viewErrLogAct, SIGNAL(triggered()), this, SLOT(viewErrorLog()));

    connect(viewTransferAct, SIGNAL(triggered()), this, SLOT(viewTransfers()));

    connect(hideAct, SIGNAL(triggered()), this, SLOT(hideWindow()));

    restAct = new QAction(translate(_OPEN), this);
    connect(restAct, SIGNAL(triggered()), this, SLOT(restoreWindow()));

    trayExitAct = new QAction(translate(_EXIT), this);
    trayExitAct->setObjectName("trayExitAct");
    connect(trayExitAct, &QAction::triggered, this, &HTTraQt::trayExit);

    connect(checkAct, SIGNAL(triggered()), this, SLOT(checkUpdates()));

    connect(contentAct, SIGNAL(triggered()), this, SLOT(contens()));

    connect(stepByStepAct, SIGNAL(triggered()), this, SLOT(stepByStep()));

    connect(aboutAct, SIGNAL(triggered()), this, SLOT(about()));

    connect(aboutQtAct, SIGNAL(triggered()), this, SLOT(aboutQt()));
}


void HTTraQt::createTrayIcon()
{
    trayIconMenu = new QMenu(this);
    trayIconMenu->setObjectName("trayIconMenu");

    trayIconMenu->addAction(restAct);
    trayIconMenu->addSeparator();

    trayIconMenu->addAction(modifyOptAct);
    trayIconMenu->addAction(viewLogAct);
    trayIconMenu->addAction(viewErrLogAct); // view err log
    trayIconMenu->addSeparator();

    trayIconMenu->addAction(aboutAct); // WinHTTrack's order
    trayIconMenu->addAction(pauseOptAct);
    trayIconMenu->addAction(trayExitAct);

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        hideAct->setEnabled(false);
        return;
    }

    QApplication::setQuitOnLastWindowClosed(false);
    trayIcon = new QSystemTrayIcon(this);

    connect(trayIcon, SIGNAL(activated(QSystemTrayIcon::ActivationReason)),
            this, SLOT(iconActivated(QSystemTrayIcon::ActivationReason)));

    trayIcon->setContextMenu(trayIconMenu);

    trayIcon->setIcon(windowIcon());
}


void HTTraQt::iconActivated(QSystemTrayIcon::ActivationReason reason)
{
    switch (reason) {
        case QSystemTrayIcon::Trigger:
            break;

        case QSystemTrayIcon::DoubleClick:
            emit restoreWindow();
            break;

        case QSystemTrayIcon::MiddleClick:
            break;

        default:
            ;
    }
}


void HTTraQt::hideWindow()
{
    // to system tray
    trayIcon->show();
    hide();
}


void HTTraQt::restoreWindow()
{
    if (trayIcon != nullptr) { // no icon when the desktop has no system tray
        trayIcon->hide();
    }

    setWindowState(windowState() & ~Qt::WindowMinimized); // un-minimize, but leave the maximized flag
    show();
    raise();
    activateWindow();
}


void HTTraQt::sessionEnding()
{
    writeGUISettings(); // the session may end the program without a close event

    if (mirrorStoppable(global_opt, termine, soft_term_requested != 0)) {
        onStopAll();
    }
}


void HTTraQt::trayExit()
{
    if (trayIcon != nullptr && trayIcon->isVisible()) {
        restoreWindow();
    }

    buttonsWidget->onStop();
}


bool HTTraQt::startWindow(const QStringList &args)
{
    return QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
}


QString HTTraQt::heldProjectDir() const
{
    return projectChosen ? currentProjectDir() : typedProjectDir;
}


void HTTraQt::newProject()
{
    // As in WinHTTrack, a window where no project name was chosen yet is reused.
    if (heldProjectDir().isEmpty()) {
        static_cast<NewProjTab*>(widgets[1])->clearEntry();
        activatePage(0);
        return;
    }

    windowStarter({});
}


static QString projectFilter()
{
    return "HTTrack project (*.whtt winprofile.ini linprofile.ini)";
}


/// Returns the project @p path names, or shows "File not found!" and returns nothing.
static std::optional<ProjectRef> findProjectOrWarn(QWidget *parent, const QString &path)
{
    const std::optional<ProjectRef> project = projectFromPath(path);

    if (!project || (!QFileInfo::exists(project->whtt()) && !isProjectDir(*project))) {
        MessageBox::exec(parent, cTranslator::translate(_ERR), cTranslator::translate(_FILENOTFOUND) + "\n" + QDir::toNativeSeparators(path), QMessageBox::Warning);
        return std::nullopt;
    }

    return project;
}


void HTTraQt::openProject()
{
    const QString path = QFileDialog::getOpenFileName(this, QString(translate(_OPENPROJ)).remove('&').section('\t', 0, 0),
                         currentWorkDir, projectFilter());

    if (!path.isEmpty()) {
        openProjectPath(path);
    }
}


bool HTTraQt::openProjectPath(const QString &path)
{
    const std::optional<ProjectRef> project = findProjectOrWarn(this, path);

    if (!project) {
        return false;
    }

    // A window that holds a project opens another one in a new window.
    const QString held = heldProjectDir();

    if (!held.isEmpty()) {
        if (QDir::cleanPath(project->dir()) == QDir::cleanPath(held)) {
            return true;
        }

        return windowStarter(QStringList(path));
    }

    (static_cast<NewProjTab*>(widgets[1]))->showProject(*project);
    addToRecent(project->whtt());
    activatePage(1);
    activatePage(2);
    return true;
}


bool HTTraQt::takesProjectDrop(const QDropEvent *event) const
{
    const QList<QUrl> urls = event->mimeData()->urls();

    if (urls.isEmpty()) {
        return false;
    }

    // WinHTTrack's main frame takes files only.
    for (const QUrl &url : urls) {
        if (!url.isLocalFile()) {
            return false;
        }
    }

    // The project, URL and progress pages have their own drop target in WinHTTrack.
    if (currentTab != 1 && currentTab != 2 && currentTab != 4) {
        return true;
    }

    const QWidget *page = widgets[currentTab];
    return !page->rect().contains(page->mapFrom(this, event->position().toPoint()));
}


void HTTraQt::dragEnterEvent(QDragEnterEvent *event)
{
    dragMoveEvent(event);
}


void HTTraQt::dragMoveEvent(QDragMoveEvent *event)
{
    if (takesProjectDrop(event)) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}


void HTTraQt::dropEvent(QDropEvent *event)
{
    if (!takesProjectDrop(event)) {
        return;
    }

    QStringList paths;

    for (const QUrl &url : event->mimeData()->urls()) {
        paths << url.toLocalFile();
    }

    event->acceptProposedAction();
    activateWindow();

    // Open after the drop returns, so an error box does not block the drag source.
    QTimer::singleShot(0, this, [this, paths]() {
        for (const QString &path : paths) {
            openProjectPath(path);
        }
    });
}


void HTTraQt::deleteProject()
{
    const QString path = QFileDialog::getOpenFileName(this, QString(translate(_DELPROJ)).remove('&'), currentWorkDir, projectFilter());

    if (!path.isEmpty()) {
        deleteProjectPath(path);
    }
}


void HTTraQt::deleteProjectPath(const QString &path)
{
    const std::optional<ProjectRef> project = findProjectOrWarn(this, path);

    if (!project) {
        return;
    }

    const bool isOpen = QDir::cleanPath(project->dir()) == QDir::cleanPath(currentProjectDir());

    if (isOpen && currentTab >= 2) {
        MessageBox::exec(this, translate(_ERR), translate(_DELETEERR) + "\n" + QDir::toNativeSeparators(project->dir()), QMessageBox::Warning);
        return;
    }

    const QString shown = QDir::toNativeSeparators(isProjectDir(*project) ? project->dir() : project->whtt());

    if (MessageBox::exec(this, translate(_QUEST), translate(_DELETECONF) + "\n" + shown, QMessageBox::Question) != QMessageBox::Yes) {
        return;
    }

    // A new project at the same path must not find this one's login.
    forgetProjectLogin(project->dir());
    QString failed;

    if (!removeProject(*project, &failed)) {
        MessageBox::exec(this, translate(_ERR), translate(_DELETEERR) + "\n" + QDir::toNativeSeparators(failed), QMessageBox::Warning);
    }

    rebuildRecentMenu();

    if (currentTab == 1) {
        activatePage(1);
    }
}


QString HTTraQt::endLine(int textId)
{
    return translate(textId).section('\n', 0, 0);
}


void HTTraQt::showEndTitle(MirrorEnd end)
{
    showTitle(endLine(mirrorEndTitleId(end)));
}


void HTTraQt::showTitle(const QString &text)
{
    const QString project = projectChosen ? currentProject + ".whtt" : translate(_NEWPROJECT);
    setWindowTitle(text + " - [" + project + "]");
}


void HTTraQt::showProjectTitle()
{
    showTitle(PROGRAM_TITLE);
}


void HTTraQt::restartWizard()
{
    static_cast<NewProjTab*>(widgets[1])->clearEntry();
    static_cast<OptionsTab*>(widgets[2])->comboAction->setCurrentIndex(0);
    static_cast<ConfirmTab*>(widgets[3])->radioStart->setChecked(true);
    static_cast<ConfirmTab*>(widgets[3])->clearSchedule();

    wizardRestarted = true;
    projectChosen = false;
    typedProjectDir.clear();
    wizardOptionsDir.clear();
    actionProject.clear();
    initOptions();
    readSettings(true);

    activatePage(0);
    showProjectTitle();
}


void HTTraQt::rememberProject()
{
    const ProjectRef project{currentWorkDir, currentProject};

    if (!writeProjectFile(project)) {
        qWarning() << "cannot write" << project.whtt();
        return;
    }

    addToRecent(project.whtt());
}


void HTTraQt::addToRecent(const QString &whtt)
{
    QSettings s = userSettings();
    s.setValue("RecentProjects", addRecentProject(s.value("RecentProjects").toStringList(), QDir::cleanPath(whtt), 4));
    rebuildRecentMenu();
}


void HTTraQt::rebuildRecentMenu()
{
    QSettings s = userSettings();
    QStringList recent;

    for (const QString &whtt : s.value("RecentProjects").toStringList()) {
        if (QFileInfo::exists(whtt)) {
            recent << whtt;
        }
    }

    if (s.contains("RecentProjects")) {
        s.setValue("RecentProjects", recent);
    }

    recentMenu->clear();

    for (int i = 0; i < recent.size(); i++) {
        QAction *act = recentMenu->addAction(QString("&%1 %2").arg(i + 1).arg(QDir::toNativeSeparators(recent.at(i))));
        act->setData(recent.at(i));
    }

    recentMenu->setEnabled(!recent.isEmpty());
}


void HTTraQt::openRecent(QAction *act)
{
    openProjectPath(act->data().toString());
}


void HTTraQt::browseSites()
{
    // WinHTTrack shows the base path's index, not the open project's.
    const QString base = currentTab == 1 ? static_cast<NewProjTab*>(widgets[1])->editBasePath->text() : currentWorkDir;
    const QString top = browseIndex(base);
    openInBrowser(QUrl::fromLocalFile(top.isEmpty() ? base : top));
}


void HTTraQt::openTreeItem(const QModelIndex &index)
{
    // fileInfo() can return "//tmp/x", which makes the URL file://tmp/x with "tmp" as the host.
    const QFileInfo info(dModel.filePath(index));

    if (!info.isFile()) {
        return;
    }

    if (info.suffix().compare("whtt", Qt::CaseInsensitive) == 0) {
        openProjectPath(info.filePath());
    } else {
        openInBrowser(QUrl::fromLocalFile(info.filePath()));
    }
}


QString HTTraQt::profileValue(const QString &dir, const QString &key)
{
    QString value = QSettings(projectProfile(dir), WIniFormat).value(key).toString();
    profile_decode(value);
    value.replace("\r\n", "\n"); // as loadOptions() does
    return value;
}


void HTTraQt::loadDefaultOptions()
{
    int ans = MessageBox::exec(this, translate(_QUEST), translate(_LOADDEFAULT), QMessageBox::Question);

    if (ans == QMessageBox::Yes) {
        readSettings(true);
    }
}


void HTTraQt::saveDefaultOptions()
{
    int ans = MessageBox::exec(this, translate(_QUEST), translate(_SAVEDEFAULT), QMessageBox::Question);

    if (ans == QMessageBox::Yes) {
        writeSettings(true); // global options
    }
}


void HTTraQt::resetToDefault()
{
    int ans = MessageBox::exec(this, translate(_QUEST), translate(_RESETDEFAULT), QMessageBox::Question);

    if (ans == QMessageBox::Yes) {
        initOptions();
        // As in WinHTTrack, the reset becomes the saved defaults, but the base folder and language stay.
        QSettings s = userSettings();
        saveOptions(&s, true);
    }
}



void HTTraQt::loadOptionsFromFile()
{
    QString fileName = QFileDialog::getOpenFileName(this, translate(_OPENFILE),
                       currentWorkDir, "HTTrack settings (*.opt winprofile.ini linprofile.ini);;All files (*)");

    if (fileName.length() == 0) {
        return;
    }

    // As in WinHTTrack, a project's own options file also selects that project, but only before one is chosen.
    const std::optional<ProjectRef> project = projectOfProfile(fileName);

    if (project && currentTab < 2) {
        (static_cast<NewProjTab*>(widgets[1]))->showProject(*project);
    }

    QSettings s(fileName, WIniFormat);

    loadOptions(&s);
}


void HTTraQt::saveOptionsAs()
{
    QFileDialog dialog(this, translate(_SAVEFILE), currentWorkDir, "HTTrack settings (*.opt);;All files (*)");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.selectFile(currentProject.isEmpty() ? QString("settings.opt") : currentProject + ".opt");

    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) {
        return;
    }

    saveOptionsTo(dialog.selectedFiles().first());
}


bool HTTraQt::saveOptionsTo(const QString &fileName)
{
    if (!prepareSettingsFile(fileName)) {
        MessageBox::exec(this, translate(_ERR), translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(fileName)), QMessageBox::Warning);
        return false;
    }

    QSettings s(fileName, WIniFormat);
    saveOptions(&s, false);
    s.sync();

    if (s.status() != QSettings::NoError) {
        MessageBox::exec(this, translate(_ERR), translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(fileName)), QMessageBox::Warning);
        return false;
    }

    return true;
}


void HTTraQt::pauseTransfer()
{
    pauseHeld = pauseOptAct->isChecked();
    reloginQueue.setUserPause(pauseOptAct->isChecked());
}


void HTTraQt::onStopAll()
{
    pauseOptAct->setChecked(false);
    pauseHeld = false; // Stop also ends an engine pause
    abortRelogin();

    // The engine waits for an open question, so answer it.
    for (LinkDialog *d : findChildren<LinkDialog *>()) {
        d->reject();
    }

    requestStop(global_opt, soft_term_requested, termine_requested);
}


void HTTraQt::addDroppedUrls(const QStringList &urls)
{
    if (MessageBox::exec(this, translate(_QUEST), translate(_ADDURLQ) + urls.join("\n"),
                         QMessageBox::Question) != QMessageBox::Yes) {
        return;
    }

    auto liveOpt = [this]() {
        return mirrorStoppable(global_opt, termine, soft_term_requested != 0) ? global_opt : NULL;
    };
    auto resume = [this]() {
        reloginQueue.setUserPause(false);
        pauseHeld = false;
    };
    auto done = [this](AddUrlsResult res) {
        pauseTransfer();

        if (res != AddUrlsResult::Added) {
            MessageBox::exec(this, translate(_WARNING), translate(_ADDURLFAIL), QMessageBox::Warning);
        }
    };
    addUrlsToMirror(this, liveOpt, urls, resume, done);
}


void HTTraQt::viewTransfers()
{
    // As in WinHTTrack, this shows the first transfer row, and nothing when it is empty.
    static_cast<ProgressTab *>(widgets[4])->showTransfer(0, 0);
}



// this is only possible, if programm installed in home directory, like firefox
// in other case only display information about update,
void HTTraQt::checkUpdates()
{
    openInBrowser(updateUrl(currentLang));
}


void HTTraQt::contens()
{
    openHelp(helpUrl(helpDirs, helpContentsPage));
}


void HTTraQt::openInBrowser(const QUrl &url)
{
    if (!urlOpener(url)) {
        MessageBox::exec(this, translate(_ERR), translate(_NOBROWSER).arg(url.isLocalFile() ? QDir::toNativeSeparators(url.toLocalFile()) : url.toDisplayString()), QMessageBox::Warning);
    }
}


void HTTraQt::openHelp(const QUrl &url, QWidget *parent)
{
    if (!urlOpener(url)) {
        MessageBox::exec(parent ? parent : this, translate(_ERR), translate(_NOHELP), QMessageBox::Warning);
    }
}


void HTTraQt::addHelpKey(QWidget *dialog, const QUrl &url)
{
    QAction *help = new QAction(dialog);
    help->setShortcut(QKeySequence(Qt::Key_F1));
    connect(help, &QAction::triggered, this, [this, dialog, url]() {
        openHelp(url, dialog);
    });
    dialog->addAction(help);
}


void HTTraQt::stepByStep()
{
    // HTTraQt copies WinHTTrack, so the guide shows its text.
    openHelp(helpUrl(helpDirs, helpGuidePage));
}


void HTTraQt::createStatusBar()
{
    QStatusBar *bar = statusBar();

    // WinHTTrack says "Ready" whenever the status bar has nothing else to show.
    connect(bar, &QStatusBar::messageChanged, bar, [bar](const QString &text) {
        if (text.isEmpty()) {
            bar->showMessage(translate(_READY));
        }
    });
    bar->showMessage(translate(_READY));
}


void HTTraQt::getOptions()
{
    if (currentProjectDir() == wizardOptionsDir) {
        return;
    }

    wizardOptionsDir = currentProjectDir();
    currentOptionsFile = projectProfile(currentProjectDir());

    // As in WinHTTrack, a project's own profile wins, and a new name keeps the URLs and options shown.
    if (currentOptionsFile.length() > 0) {
        readSettings(false); // project
    } else if (isLinkFile(currentProjectDir() + "/hts-cache/winprofile.ini") || isLinkFile(currentProjectDir() + "/linprofile.ini")) {
        readSettings(true); // a refused profile gets the defaults, not the options of the project shown before
    }
}


void HTTraQt::writeGUISettings(void)
{
    QSettings s = userSettings();
    s.setValue("geometry", saveGeometry());
    s.setValue("treeSplitter", splitter_2->saveState());
    s.setValue("WorkDir", currentWorkDir);
    s.setValue("LANGUAGE", currentLang);
    int i = 0;

    for (QStringList::Iterator iDir = lastDirs.begin(); iDir != lastDirs.end(); iDir++, i++) {
        if (i > 8) { // max last dirs
            break;
        }

        s.setValue("LASDIR" + QString::number(i), (*iDir));
    }

    s.sync();
}


bool HTTraQt::writeSettings(bool global)
{
    if (global) {
        QSettings s = userSettings();
        s.setValue("WorkDir", currentWorkDir);
        s.setValue("LANGUAGE", currentLang);
        saveOptions(&s, true);
        return true;
    }

    if (currentProject.isEmpty()) {
        return true;
    }

    QDir().mkpath(currentProjectDir() + "/hts-cache");
    return saveOptionsTo(currentProjectDir() + "/hts-cache/winprofile.ini");
}

void HTTraQt::readGUISettings()
{
#if !defined(Q_OS_WIN) && !defined(Q_OS_DARWIN)
    // It may hold the proxy password. Windows keeps it in the registry, and macOS makes it owner-only.
    const QString conf = userSettings().fileName();
    QDir().mkpath(QFileInfo(conf).absolutePath());
    prepareSettingsFile(conf);
#endif
    // The import may copy the proxy password, so it runs once the file is owner-only.
    importLegacySettings();
    QSettings s = userSettings();
    bool restored = false;

    if (s.contains("geometry")) {
        // Qt refuses a geometry saved on a screen of another width.
        restored = restoreGeometry(s.value("geometry").toByteArray());
    } else if (s.contains("size")) { // saved by older versions
        resize(s.value("size").toSize());
        move(s.value("pos", QPoint(200, 200)).toPoint());
        restored = true;
    }

    if (!restored) {
        // Like WinHTTrack, the first run opens maximized, and un-maximizing still gives a usable size.
        resize(840, 640);
        setWindowState(windowState() | Qt::WindowMaximized);
    }

    // A collapsed page would stay hidden on every start.
    splitter_2->setCollapsible(1, false);
    splitter_2->restoreState(s.value("treeSplitter").toByteArray());
    currentLang = s.value("LANGUAGE").toString();
    endNoticeAct->setChecked(s.value("EndNotice", false).toBool()); // off by default, because WinHTTrack binds no sound
    for (int i = 0; i < 8; i++) {
        QString d = s.value("LASDIR" + QString::number(i)).toString();
        QDir dr;

        if (d.length() == 0) {
            break;
        }

        if (dr.exists(d) == true) {
            lastDirs << d;
        }
    }

    helpDirs = helpRoots(currentAppDir);
}


void HTTraQt::readSettings(bool global)
{
    std::unique_ptr<QSettings> s;
    QString fname;

    QString text;

    if (global == true) {
        // Only the first load picks the base folder, so loading defaults keeps the open project's.
        if (currentWorkDir.isEmpty()) {
            QSettings g = userSettings();
            currentWorkDir = g.value(QString("WorkDir"), QString(QDir::homePath() + "/My Web Sites")).toString();
        }
    } else {
        fname = projectProfile(currentProjectDir());
    }

    if (fname.length() == 0) { // file not found, global settings
        s.reset(new QSettings(userSettings()));
    } else {
        // A profile saved by an older version may still be readable by others.
        makePrivateFile(fname);
        s.reset(new QSettings(fname, WIniFormat));
    }

    currentOptionsFile = fname;

    loadOptions(s.get());

    if (fname.isEmpty()) {
        SetProfile("CurrentAction", 0); // older versions saved it in the defaults
    }
}


void HTTraQt::onQuit()
{
    quit();
}


void HTTraQt::activatePage(int pageNum)
{
    // The title said how the mirror ended.
    if (currentTab == 5) {
        showProjectTitle();
    }

    switch (pageNum) {
        case 0: { // start tab
            // WinHTTrack keeps the name the project page was left with, so New and Open then use a new window.
            if (currentTab == 1) {
                NewProjTab *tab = static_cast<NewProjTab*>(widgets[1]);
                const QString base = tab->editBasePath->text();
                const QString name = usableProjectName(base, tab->comboProjName->currentText());
                typedProjectDir = name.isEmpty() ? QString() : base + "/" + name;
            }

            currentTab = 0;
            menuPreferences->setEnabled(true); // WinHTTrack greys it only during and after a mirror

            // actions
            browseAct->setEnabled(true);

            viewLogAct->setEnabled(false);
            viewErrLogAct->setEnabled(false);
            pauseOptAct->setEnabled(false);
            viewTransferAct->setEnabled(false);
            modifyOptAct->setEnabled(false);

            break;
        }

        case 1: { // new project tab or select project
            menuPreferences->setEnabled(true);
            (static_cast<NewProjTab*>(widgets[1]))->editBasePath->setText(currentWorkDir);
            // An unchanged path sends no textChanged, so list the projects made since the page was last shown.
            (static_cast<NewProjTab*>(widgets[1]))->rebuildDirList();

            if (!wizardRestarted) { // a new wizard starts with no name, as in WinHTTrack
                (static_cast<NewProjTab*>(widgets[1]))->selectProj(currentProject);
            }

            currentTab = 1;

            //actions
            browseAct->setEnabled(true);

            viewLogAct->setEnabled(false);
            viewErrLogAct->setEnabled(false);
            pauseOptAct->setEnabled(false);
            viewTransferAct->setEnabled(false);
            modifyOptAct->setEnabled(false);

            break;
        }

        case 2: { // options tab
            menuPreferences->setEnabled(true);
            if (currentTab == 1) {   // prüfe, ob die parameter i.o. sind: aus NewProjTab
                if ((static_cast<NewProjTab*>(widgets[1]))->testIt() == false) {   // projektname muss vorhanden sein
                    return;
                }
            }

            bool nProj = rebuildWorkDirView();

            if (currentTab == 1) {
                // A child of the project folder, so that the tree opens the project folder.
                dirView->scrollTo(dModel.index(currentProjectDir() + "/hts-cache"));
            }

            QString url;
            GetProfile("CurrentUrl", url);
            (static_cast<OptionsTab*>(widgets[2]))->textEdit->setPlainText(url);

            QString urlFile;
            GetProfile("CurrentURLList", urlFile);
            (static_cast<OptionsTab*>(widgets[2]))->label1286->setText(urlFile);

            QComboBox *actionBox = (static_cast<OptionsTab*>(widgets[2]))->comboAction;

            // Open on the project's saved action, as WinHTTrack does.
            if (actionProject != currentProjectDir()) {
                actionProject = currentProjectDir();
                int savedAction = 0;
                GetProfile("CurrentAction", savedAction);
                actionBox->setCurrentIndex(savedAction >= 0 && savedAction < actionBox->count() ? savedAction : 0);
            }

            if (nProj == false) {
                (static_cast<OptionsTab*>(widgets[2]))->updateLastAction();
                getOptions();
            } else {
                // With no cache, only a continue action falls back to Download, as in WinHTTrack.
                if (isContinueAction(actionBox->currentIndex())) {
                    actionBox->setCurrentIndex(0);
                }

                getOptions(); // a project not mirrored yet keeps its saved options
            }

            currentTab = 2;
            projectChosen = true;
            showProjectTitle();

            //actions
            browseAct->setEnabled(true); // always enabled, as in WinHTTrack

            viewLogAct->setEnabled(false);
            viewErrLogAct->setEnabled(false);
            pauseOptAct->setEnabled(false);
            viewTransferAct->setEnabled(false);
            modifyOptAct->setEnabled(false);

            break;
        }

        case 3: { // confirm tab with delay time
            if (currentTab == 2) {
                if ((static_cast<OptionsTab*>(widgets[2]))->testIt() == false) {
                    return;
                }

                const int action = (static_cast<OptionsTab*>(widgets[2]))->comboAction->currentIndex();

                if (isContinueAction(action) && !checkContinue(true)) {
                    return;
                }
            }

            QString url = (static_cast<OptionsTab*>(widgets[2]))->textEdit->toPlainText();
            SetProfile("CurrentUrl", url);

            QString urlFile = (static_cast<OptionsTab*>(widgets[2]))->urlListFile();
            SetProfile("CurrentURLList", urlFile);

            currentTab = 3;

            getMainOptionsFromGUI();

            // check current action, if
            QString prDir;
            prDir =  currentWorkDir + "/" + currentProject + "/";

            //actions
            browseAct->setEnabled(true); // always enabled, as in WinHTTrack

            viewLogAct->setEnabled(false);
            viewErrLogAct->setEnabled(false);
            pauseOptAct->setEnabled(false);
            viewTransferAct->setEnabled(false);
            modifyOptAct->setEnabled(false);

            menuPreferences->setEnabled(true);
            break;
        }

        case 4: { // progress tab
            // Refuse before leaving the confirm page.
            if (cmdArgumentsOptions((static_cast<OptionsTab*>(widgets[2]))->comboAction->currentIndex()).isEmpty()) {
                MessageBox::exec(this, translate(_ERR), "The engine could not read the project settings. "
                                 "Check the proxy address and port, "
                                 "and keep each setting under 32000 bytes.", QMessageBox::Critical);
                return;
            }

            // an address word the engine refuses aborts the mirror, so name it while the box can be edited
            QString url;
            GetProfile("CurrentUrl", url);
            const QString word = refusedLaunchWord(url, translate(_LAUNCH_WORD_CUT));

            if (!word.isEmpty()) {
                MessageBox::execWords(this, translate(_ERR), translate(_LAUNCH_URL_REFUSED), launchWordList({word}, translate(_AND_MORE)));
                return;
            }

            // the box may come from a project made elsewhere
            const QStringList dangerous = dangerousLaunchWords(url, translate(_LAUNCH_WORD_CUT));

            if (!dangerous.isEmpty()) {
                MessageBox::execWords(this, translate(_ERR), translate(_LAUNCH_URL_DANGEROUS), launchWordList(dangerous, translate(_AND_MORE)));
                return;
            }

            QString rules;
            GetProfile("WildCardFilters", rules);
            const QStringList dangerousRules = dangerousLaunchWords(rules, translate(_LAUNCH_WORD_CUT));

            if (!dangerousRules.isEmpty()) {
                MessageBox::execWords(this, translate(_ERR), translate(_LAUNCH_RULES_DANGEROUS), launchWordList(dangerousRules, translate(_AND_MORE)));
                return;
            }

            const QStringList dropped = droppedProfileWords();

            if (!dropped.isEmpty()
                    && !MessageBox::askWords(this, translate(_QUEST), translate(_PROFILE_DROPPED),
                                             launchWordList(dropped, QString(), dropped.size()), translate(_START_ANYWAY))) {
                return;
            }

            if (userStructureDropped()) { // as WinHTTrack, warn, then mirror with the default naming
                MessageBox::exec(this, translate(_WARNING), translate(_USERDEF_DROPPED), QMessageBox::Warning);
            }

            if (!startEngineNetwork()) {
                MessageBox::exec(this, translate(_ERR), translate(_WINSOCK_FAILED), QMessageBox::Critical);
                return;
            }

            // The one save before a launch: nothing is copied into the project, and no engine runs, without it.
            if (!writeSettings(false)) {
                return;
            }

            rememberProject();

            if (!resetOptionsLog(currentProjectDir())) {
                MessageBox::exec(this, translate(_ERR), translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(currentProjectDir() + "/hts-cache/doit.log")), QMessageBox::Warning);
                return;
            }

            currentTab = 4;

            //actions
            browseAct->setEnabled(true);

            viewLogAct->setEnabled(true);
            viewErrLogAct->setEnabled(true);
            pauseOptAct->setEnabled(true);
            viewTransferAct->setEnabled(true);
            modifyOptAct->setEnabled(true);

            menuPreferences->setEnabled(false);

            for (int i = 1; i < NStatsBuffer; i++) {
                (static_cast<ProgressTab*>(widgets[4]))->progressSheet->setRowHidden(i, true);
            }

            launch();

            break;
        }

        case 5: { // log tab
            currentTab = 5;

            // actions
            browseAct->setEnabled(true);

            viewLogAct->setEnabled(false);
            viewErrLogAct->setEnabled(false);
            pauseOptAct->setEnabled(false);
            viewTransferAct->setEnabled(false);
            modifyOptAct->setEnabled(false);

            menuPreferences->setEnabled(false);
            break;
        }

        default:
            break;
    }

    for (int i = 0; i <= 5; i++) {
        if (i == pageNum) {
            if (widgets[i]->isHidden() == true) {
                widgets[i]->show();
            }
        } else {
            if (widgets[i]->isHidden() == false) {
                widgets[i]->hide();
            }
        }
    }

    buttonsWidget->onButtons(pageNum);

    if (pageNum == 1) {
        static_cast<NewProjTab *>(widgets[1])->updateNext();
    }
    fitScrollArea(pagesScroll);
}


void HTTraQt::viewLog()
{
    showLogWindow(false);
}


void HTTraQt::viewErrorLog()
{
    showLogWindow(true);
}


void HTTraQt::notifyMirrorEnd()
{
    if (!endNoticeAct->isChecked()) {
        return;
    }

    QApplication::beep();
    QApplication::alert(this);
}


void HTTraQt::showLogWindow(bool errors)
{
    const QString dir = currentWorkDir + "/" + currentProject;

    if (logWindow != nullptr && logWindowDir == dir) {
        logWindow->showLog(errors);
        logWindow->setWindowState(logWindow->windowState() & ~Qt::WindowMinimized);
        logWindow->raise();
        logWindow->activateWindow();
        return;
    }

    if (QFile::exists(dir + "/hts-log.txt") || QFile::exists(dir + "/hts-err.txt")) {
        if (logWindow != nullptr) { // another project's log
            logWindow->close();
        }

        LogDialog *dialog = new LogDialog(dir, errors, this);
        addHelpKey(dialog, helpUrl(helpDirs, helpContentsPage));
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
        logWindow = dialog;
        logWindowDir = dir;
        return;
    }

    QString l = translate(_NOLOGFILES);
    l.replace("%s", currentProject);
    MessageBox::exec(this, translate(_ERROR), l, QMessageBox::Warning);
}

bool HTTraQt::readLangDir()
{
    catalogs = listCatalogs(langRoots(currentAppDir));

    const int at = pickCatalog(catalogs, currentLang, QLocale::system());

    // Without catalogs a saved choice is kept, so it comes back once they are installed.
    if (at >= 0) {
        currentLang = catalogs[at].fileBase;
    } else if (!catalogs.isEmpty() || currentLang.isEmpty()) {
        currentLang = "English";
    }

    langMenu = menuPreferences->addMenu(translate(_LANGUAGE));
    langGroup = new QActionGroup(this);

    if (catalogs.isEmpty()) {
        QAction *english = new QAction("English", langPrefAct);
        english->setCheckable(true);
        english->setChecked(true);
        english->setData(QString("English"));
        langGroup->addAction(english);
        langMenu->addAction(english);
        actLangSelect.push_back(english);
    }

    for (const LangCatalog &c : catalogs) {
        QAction *tmpAction = new QAction(c.name, langPrefAct);
        tmpAction->setCheckable(true);
        tmpAction->setData(c.fileBase);
        tmpAction->setChecked(c.fileBase == currentLang);
        langGroup->addAction(tmpAction);
        langMenu->addAction(tmpAction);
        actLangSelect.push_back(tmpAction);
    }

    connect(langGroup, SIGNAL(triggered(QAction*)), this, SLOT(setLang(QAction*)));

    return !catalogs.isEmpty();
}


void HTTraQt::setLang(QAction* mnu)
{
    mnu = langGroup->checkedAction();
    currentLang = mnu->data().toString();

    if (getLangTable() == false) {
        qDebug() << "setLang" << false;
    }

    disconnect(langGroup, SIGNAL(triggered(QAction*)), this, SLOT(setLang(QAction*)));

    mnu->setChecked(true);

    connect(langGroup, SIGNAL(triggered(QAction*)), this, SLOT(setLang(QAction*)));

    setLangGUI();
}


void HTTraQt::offerLanguage()
{
    // Any stored language, chosen or kept, means the question was asked.
    if (userSettings().contains("LANGUAGE") || langGroup->actions().size() < 2) {
        return;
    }

    QDialog dialog(this);
    dialog.setObjectName("firstRunLanguage");
    QString title = translate(_LANGPREF);

    while (title.endsWith('.') || title.endsWith(QChar(0x2026))) {
        title.chop(1);
    }

    dialog.setWindowTitle(title.trimmed());

    QComboBox *box = new QComboBox(&dialog);

    for (const QAction *act : langGroup->actions()) {
        box->addItem(act->text(), act->data());
    }

    box->setCurrentIndex(int(langGroup->actions().indexOf(langGroup->checkedAction())));

    QLabel *label = new QLabel(translate(_LANGUAGE), &dialog);
    label->setBuddy(box);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(translate(_OK));
    buttons->button(QDialogButtonBox::Cancel)->setText(translate(_CANCEL));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    QGridLayout *layout = new QGridLayout(&dialog);
    layout->addWidget(label, 0, 0);
    layout->addWidget(box, 0, 1);
    layout->addWidget(buttons, 1, 0, 1, 2);

    if (dialog.exec() == QDialog::Accepted) {
        QAction *act = langGroup->actions().value(box->currentIndex());

        if (act != nullptr && !act->isChecked()) {
            act->trigger(); // the language menu's own path loads and applies it
        }
    }

    QSettings s = userSettings();
    s.setValue("LANGUAGE", currentLang);
    s.sync();
}


bool HTTraQt::getLangTable()
{
    const int at = findCatalog(catalogs, currentLang);
    const bool loaded = at >= 0 && loadTranslation(catalogs[at].engineFile);

    // A failed load leaves the English texts.
    selectedLang = loaded ? catalogs[at].iso : QString("en");
    setQtTranslation(selectedLang);
    return loaded;
}


void HTTraQt::setLangGUI()
{
    (static_cast<StartTab*>(widgets[0]))->translateTab();
    (static_cast<NewProjTab*>(widgets[1]))->translateTab();
    (static_cast<OptionsTab*>(widgets[2]))->translateTab();
    (static_cast<ConfirmTab*>(widgets[3]))->translateTab();
    (static_cast<ProgressTab*>(widgets[4]))->translateTab();
    (static_cast<FinalTab*>(widgets[5]))->translateTab();

    const std::optional<MirrorEnd> end = (static_cast<FinalTab*>(widgets[5]))->lastEnd();

    if (currentTab == 5 && end) {
        showEndTitle(*end);
    } else if (currentTab < 4) {
        showProjectTitle(); // the progress page titles itself on its next refresh
    }

    // actions translate
    translateActions();

    rebuildWorkDirView();
}


void HTTraQt::translateActions(QAction* act, int id)
{
    const QString str = translate(id);

    if (str.length() == 0) {
        return;
    }

    act->setText(str.section('\t', 0, 0));
}


// Gives each action of one menu its Alt letter, as WinHTTrack's English menus have (see withMnemonics()).
static void addMnemonics(const QList<QPair<QAction *, QChar> > &actions)
{
    QList<QPair<QString, QChar> > items;

    for (const QPair<QAction *, QChar> &a : actions) {
        items << qMakePair(a.first->text(), a.second);
    }

    const QStringList texts = withMnemonics(items);

    for (int i = 0; i < actions.size(); i++) {
        actions[i].first->setText(texts[i]);
    }
}


void HTTraQt::translateActions()
{
    buttonsWidget->translateButtons();

    dirView->setToolTip(translate(_PROJ_TREE_TIP));
    menuFile->setTitle(translate(_FILE));

    translateActions(newProjAct, _P18);

    translateActions(openProjAct, _OPENPROJ);
    translateActions(delProjAct, _DELPROJ);
    recentMenu->setTitle(translate(_RECENTPROJ));
    translateActions(browseAct, _P23);
    browsProjAct->setStatusTip ( translate ( _BROWSEEXISTS ) );

    translateActions(exitAct, _EXIT);

    menuPreferences->setTitle(translate(_PREF));
    translateActions(loadDefOptAct, _LOADDEF);

    translateActions(saveOptAct, _SAVEDEF);

    translateActions(resetOptToDefAct, _RESETTODEF);
    translateActions(endNoticeAct, _END_NOTICE);

    translateActions(loadOptAct,  _LOADOPT);

    translateActions(saveOptAsAct, _SAVEOPTAS);
    langMenu->setTitle(translate(_LANGPREF));

    menuMirror->setTitle(translate(_MIRROR));
    translateActions(modifyOptAct, _MODIFYOPT);

    pauseOptAct->setCheckable(true);
    translateActions(pauseOptAct, _PAUSETRANSF);

    menuLog->setTitle(translate(_LOG));
    translateActions(viewLogAct, _VIEW_LOG);

    translateActions(viewErrLogAct, _VIEWERRLOG);
    translateActions(viewTransferAct, _VIEWFILETRANSFERS);

    menuWindow->setTitle(translate(_WINDOW));
    translateActions(hideAct, _HIDE);
    translateActions(restAct, _OPEN);
    translateActions(trayExitAct, _EXIT);

    menuHelp->setTitle(translate(_HELP));
    translateActions(checkAct, _CHECK_UPDATES);
    translateActions(stepByStepAct, _STEPBYSTEP);
    translateActions(contentAct, _CONTENTS);
    translateActions(aboutAct, _ABOUTPROG);
    translateActions(aboutQtAct, _ABOUTQT);

    // WinHTTrack's letters, which other languages replace with free ones.
    addMnemonics({{menuFile->menuAction(), 'F'}, {menuPreferences->menuAction(), 'P'}, {menuMirror->menuAction(), 'M'},
        {menuLog->menuAction(), 'L'}, {menuWindow->menuAction(), 'W'}, {menuHelp->menuAction(), 'H'}});
    addMnemonics({{newProjAct, 'N'}, {openProjAct, 'O'}, {delProjAct, 'D'}, {browseAct, 'B'}, {exitAct, 'x'}});
    addMnemonics({{modifyOptAct, 'M'}});
    addMnemonics({{viewLogAct, 'V'}});
    addMnemonics({{aboutAct, 'A'}, {checkAct, 'C'}});

    // Here and not in createActions(), which runs before the catalog loads.
    newProjAct->setStatusTip(translate(_OPENGUI));
    browseAct->setStatusTip(translate(_BROWSEEXISTS));
    loadDefOptAct->setStatusTip(translate(_LOADDEF));
    saveOptAct->setStatusTip(translate(_SAVEDEF));
    resetOptToDefAct->setStatusTip(translate(_RESETTODEF));
    loadOptAct->setStatusTip(translate(_LOADOPT));
    exitAct->setStatusTip(translate(_EXIT));
    saveOptAsAct->setStatusTip(translate(_SAVEOPTAS));
    langPrefAct->setStatusTip(translate(_LANGPREF));
    modifyOptAct->setStatusTip(translate(_MODIFYOPT));
    pauseOptAct->setStatusTip(translate(_PAUSETRANSF));
    viewLogAct->setStatusTip(translate(_VIEW_LOG));
    viewErrLogAct->setStatusTip(translate(_VIEWERRLOG));
    viewTransferAct->setStatusTip(translate(_VIEWFILETRANSFERS));
    hideAct->setStatusTip(translate(_HIDE));
    checkAct->setStatusTip(translate(_CHECK_UPDATES));
    contentAct->setStatusTip(translate(_CONTENTS));
    stepByStepAct->setStatusTip(translate(_STEPBYSTEP));
    aboutAct->setStatusTip(translate(_ABOUTPROG));
    aboutQtAct->setStatusTip(translate(_ABOUTQT));
}


void HTTraQt::quit()
{
    if (!quitConfirmed) {
        // WinHTTrack asks only in the middle of the wizard, and during a mirror.
        const bool ask = mth != NULL || currentTab == 1 || currentTab == 3 || currentTab == 4;

        // A second Exit can confirm while this box is open, and must not press Stop twice.
        if (ask && (MessageBox::exec(this, translate(_QUIT), translate(_REALLYQUIT), QMessageBox::Question) == QMessageBox::No
                    || quitConfirmed)) {
            return;
        }

        writeGUISettings();
        quitConfirmed = true;
    }

    // The engine must end the mirror itself, so that the next run can continue it.
    if (mth != NULL) {
        onStopAll();
        return;
    }

    qApp->quit();
}


void HTTraQt::closeEvent(QCloseEvent* ce)
{
    // Qt 6 sends this event again from qApp->quit().
    if (quitConfirmed && mth == NULL) {
        ce->accept();
        return;
    }

    ce->ignore();
    quit();
}


void HTTraQt::aboutQt()
{
    QMessageBox::aboutQt(this, PROGRAM_NAME);
}


void HTTraQt::linkBanner(QLabel *banner)
{
    banner->setCursor(Qt::PointingHandCursor);
    banner->installEventFilter(this);
}


bool HTTraQt::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
        openInBrowser(QUrl(HTTRACK_STR));
        return true;
    }

    return QMainWindow::eventFilter(watched, event);
}


void HTTraQt::about()
{
    AboutDialog ad(this);
    addHelpKey(&ad, helpUrl(helpDirs, helpContentsPage));
    ad.exec();
}


void HTTraQt::getMainOptionsFromGUI()
{
    QString str;
    QStringList sList;

    str = (static_cast<OptionsTab*>(widgets[2]))->textEdit->toPlainText();
    SetProfile("CurrentUrl", str);

    //end of combobox
    str = (static_cast<OptionsTab*>(widgets[2]))->urlListFile();
    SetProfile("CurrentURLList", str);
}


void HTTraQt::gOptions(bool dialog)
{
    if (mth == NULL ) {
        return;
    }

    // The tray can ask again, and the end of the mirror closes only one dialog.
    if (dialog && optionsWindow) {
        optionsWindow->raise();
        optionsWindow->activateWindow();
        return;
    }

    OptionsDialog *oDia = nullptr;
    QString rulesBefore, rules;
    GetProfile("WildCardFilters", rulesBefore);
    bool accepted = true;

    if (dialog == true) {
        oDia = new OptionsDialog(this);
        optionsWindow = oDia;
        accepted = oDia->exec() == QDialog::Accepted;
    }

    if (global_opt != NULL && accepted) {
        const LiveReport live = applyLiveOptions(global_opt);
        GetProfile("WildCardFilters", rules);
        const bool rulesSent = sendChangedRules(global_opt, rulesBefore, rules);
        QStringList report;

        // only words this edit added, because the launch already named the others
        const QStringList dropped = rulesSent ? newDroppedScanWords(rulesBefore, rules) : QStringList();

        if (!dropped.isEmpty()) {
            report << translate(_RULES_DROPPED) + "\n    " + dropped.join("\n    ");
        }

        if (!live.refused.isEmpty()) {
            report << translate(_LIVE_REFUSED) + "\n    " + live.refused.join("\n    ");
        }

        if (!live.lowered.isEmpty()) {
            report << translate(_LIVE_LOWERED) + "\n    " + live.lowered.join("\n    ") + "\n"
                   + translate(_LIVE_CAPS).arg(global_opt->maxsoc).arg(global_opt->maxrate).arg(global_opt->maxconn);
        }

        // global_opt can be freed from here on, because the mirror may end while a box is open.
        if (!rulesSent) {
            SetProfile("WildCardFilters", rulesBefore); // the profile must not show rules the mirror lacks
            MessageBox::exec(this, translate(_ERR), translate(_LIVE_RULES_BAD), QMessageBox::Warning);
        }

        if (!report.isEmpty()) {
            MessageBox::exec(this, translate(_WARNING), report.join("\n\n"), QMessageBox::Warning);
        }
    }

    if (dialog == true) {
        delete oDia;
        writeSettings(false);
    }
}


void HTTraQt::setOptions()
{
    gOptions(false); // without dialog
}


void HTTraQt::modifyOptions()
{
    gOptions(true);
}


void HTTraQt::setMainOptionsToGUI()
{
    QString str;

    readSettings(true);
    GetProfile("CurrentUrl", str);
    str.replace(" ", "\n");

    (static_cast<OptionsTab*>(widgets[2]))->textEdit->setPlainText(str);

    GetProfile("CurrentURLList", str);
    (static_cast<OptionsTab*>(widgets[2]))->label1286->setText(str);
}

