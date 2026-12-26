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
#include "includes/FinalTab.h"
#include "includes/stoprequest.h"
#include "includes/addurls.h"
#include "includes/mirrorend.h"
#include "includes/keepawake.h"
#include "includes/resourcedirs.h"
#include "includes/LogDialog.h"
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


int MessageBox::exec(void* p, const QString &title, const QString &text, int ticon)
{
    int ret;
    QMessageBox* msgBox = NULL;

    msgBox = new QMessageBox((QWidget*)p);
    msgBox->setIcon((QMessageBox::Icon)ticon);
    msgBox->setWindowTitle(title);
    msgBox->setText(text);

    if (ticon == QMessageBox::Question) {
        msgBox->setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        msgBox->button(QMessageBox::Yes)->setText(translate(_YES));
        msgBox->button(QMessageBox::No)->setText(translate(_NO));
    } else {
        msgBox->setStandardButtons(QMessageBox::Yes);
        msgBox->button(QMessageBox::Yes)->setText(translate(_OK));
    }

    ret = msgBox->exec();

    delete msgBox;

    return ret;
}


void MessageBox::execWords(QWidget *parent, const QString &title, const QString &text, const QString &words)
{
    QDialog box(parent);
    box.setWindowTitle(title);
    QGridLayout *grid = new QGridLayout(&box);

    QLabel *icon = new QLabel;
    const int iconSize = box.style()->pixelMetric(QStyle::PM_MessageBoxIconSize, nullptr, &box);
    icon->setPixmap(box.style()->standardIcon(QStyle::SP_MessageBoxCritical, nullptr, &box).pixmap(iconSize));
    grid->addWidget(icon, 0, 0, 3, 1, Qt::AlignTop);

    QLabel *above = new QLabel(text.section("%1", 0, 0).trimmed());
    QLabel *below = new QLabel(text.section("%1", 1).trimmed());
    above->setObjectName("wordsAbove");
    below->setObjectName("wordsBelow");

    for (QLabel *l : {above, below}) {
        l->setTextFormat(Qt::PlainText);
        l->setWordWrap(true);
    }

    // the list scrolls, so the text and OK stay on screen
    QPlainTextEdit *list = new QPlainTextEdit(words);
    list->setObjectName("wordList");
    list->setReadOnly(true);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok);
    buttons->button(QDialogButtonBox::Ok)->setText(translate(_OK));
    QObject::connect(buttons, &QDialogButtonBox::accepted, &box, &QDialog::accept);

    grid->addWidget(above, 0, 1);
    grid->addWidget(list, 1, 1);
    grid->addWidget(below, 2, 1);
    grid->addWidget(buttons, 3, 0, 1, 2);
    box.exec();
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


/// Deletes the bundles of the project in PROJECTDIR, and the cookies of KEYS and of those bundles from its cookies.txt.
/// With CLEARED, deletes only the bundles it names, and keeps the cookies of the others.
/// Returns the cookie files it could not rewrite.
static QStringList forgetLoginFiles(const QString &projectDir, QStringList keys, const QSet<QString> *cleared)
{
    QDir bundles(projectDir + "/hts-bundles");
    QStringList keep;

    for (const QString &f : bundles.entryList(QStringList("*.hts"), QDir::Files)) {
        QFile bundle(bundles.filePath(f));
        const QByteArray text = bundle.open(QIODevice::ReadOnly) ? bundle.readAll() : QByteArray();
        bundle.close();

        if (cleared == nullptr || cleared->contains(f)) {
            bundles.remove(f);
            keys << loginCookieKeys(QString::fromUtf8(text));
        } else {
            // A login made after Clear wrote this bundle, so it stays signed in.
            keep << loginCookieKeys(QString::fromUtf8(text));
        }
    }

    for (const QString &k : keep) {
        keys.removeAll(k);
    }

    QStringList failed;

    // The engine saves the bundle cookies into cookies.txt, so the next mirror would still be signed in.
    for (const QString &jar : {
                QString("cookies.txt"), QString("hts-cache/cookies.txt")
            }) {
        if (!dropLoginCookies(QDir(projectDir).filePath(jar), keys)) {
            failed << QDir(projectDir).filePath(jar);
        }
    }

    return failed;
}


/// Tells the user that each of FILES was not saved.
static void warnNotSaved(HTTraQt *app, const QStringList &files)
{
    for (const QString &f : files) {
        MessageBox::exec(app, app->translate(_ERR), app->translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(f)),
                         QMessageBox::Warning);
    }
}


void HTTraQt::dropBundleSuffixes(const QString &projectDir, const QSet<QString> &files)
{
    QSet<QString> names;

    for (const QString &f : files) {
        names.insert(QFileInfo(f).completeBaseName());
    }

    if (loginsHeldFor(currentProjectDir(), projectDir)) {
        QTextEdit *box = static_cast<OptionsTab*>(widgets[2])->textEdit;
        box->setPlainText(loginDropBundleSuffixes(box->toPlainText(), names));
        QString url;
        GetProfile("CurrentUrl", url);
        SetProfile("CurrentUrl", loginDropBundleSuffixes(url, names));
    }

    // Only the addresses change, because the open project may hold unsaved options.
    const QString file = projectProfile(projectDir);

    if (file.isEmpty()) {
        return;
    }

    QSettings s(file, WIniFormat);
    QString saved = s.value("CurrentUrl").toString();
    profile_decode(saved);
    QString dropped = loginDropBundleSuffixes(saved, names);
    const bool changed = dropped != saved;
    profile_code(dropped);

    // Qt caches a value it failed to write, so sync() retries it and reports the failure again.
    if (!changed || prepareSettingsFile(file)) {
        if (changed) {
            s.setValue("CurrentUrl", dropped);
        }

        s.sync();

        if (s.status() == QSettings::NoError) {
            return;
        }
    }

    warnNotSaved(this, QStringList(file));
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

    QDir bundles(projectDir + "/hts-bundles");
    QSet<QString> cleared;

    for (const QString &f : bundles.entryList(QStringList("*.hts"), QDir::Files)) {
        QFile bundle(bundles.filePath(f));
        cleared.insert(f);

        if (bundle.open(QIODevice::ReadOnly)) {
            keys << loginCookieKeys(QString::fromUtf8(bundle.readAll()));
        }
    }

#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    keys << loginCookieKeys(loginCookiesText(loginProfileCookies(this, projectDir)));
#endif
    keys.removeDuplicates();

    // The running mirror reads its bundles and its cookies, so they go when it ends, and its login walls go now.
    if (global_opt != NULL && loginsHeldFor(currentProjectDir(), projectDir)) {
        loginFilesToDrop = projectDir;
        cookiesToDrop << keys;
        bundlesToDrop.unite(cleared);
        abortRelogin();
    } else {
        warnNotSaved(this, forgetLoginFiles(projectDir, keys, nullptr));
        dropBundleSuffixes(projectDir, cleared + held);
    }
}


void HTTraQt::forgetProjectLogin(const QString &projectDir)
{
    dropProjectLogins(projectDir);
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
    connect(win, &BrowserLoginWindow::cleared, this, &HTTraQt::dropProjectLogins);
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
    const QStringList errors = loginWriteBundles(logins, projectDir + "/hts-bundles");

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
    if (!reloginQueue.post(request)) {
        return false;
    }

    QMetaObject::invokeMethod(this, [this]() {
        if (!reloginQueue.busy()) {
            nextRelogin();
        }
    }, Qt::QueuedConnection);
    return true;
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
    const LoginBundleResult r = loginRewriteBundle(login, request.login, bundleDir, request.bundle);

    if (!r.ok) {
        hts_log_print(global_opt, LOG_WARNING, "New login for bundle %s not saved: %s", bundle.constData(),
                      r.error.toUtf8().constData());
        nextRelogin();
        return;
    }

    // A Clear made before this login no longer deletes its bundle.
    bundlesToDrop.remove(r.name + ".hts");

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

    // wait time, if entered
    QString hh, mm, ss;
    bool okHH, okMM, okSS;
    int  intHH, intMM, intSS;
    intHH = intMM = intSS = 0;

    hh = (static_cast<ConfirmTab*>(widgets[3]))->labelHH->text(); // HH
    mm = (static_cast<ConfirmTab*>(widgets[3]))->labelMM->text(); // MM
    ss = (static_cast<ConfirmTab*>(widgets[3]))->labelSS->text(); // SS

    if (hh.length() > 0) {
        intHH = hh.toInt(&okHH);
    }

    if (intHH < 0 || intHH > 23) {
        okHH = false;
        intHH = 0;
    }

    if (mm.length() > 0) {
        intMM = mm.toInt(&okMM);
    }

    if (intMM < 0 || intMM > 59) {
        okMM = false;
        intMM = 0;
    }

    if (ss.length() > 0) {
        intSS = ss.toInt(&okSS);
    }

    if (intSS < 0 || intSS > 59) {
        okSS = false;
        intSS = 0;
    }

    if (intHH > 0 || intMM > 0 || intSS > 0) {
        // -#u makes the engine wait until this time of day before it starts.
        cmdOpt += " -#u" + QString::number(intHH * 3600 + intMM * 60 + intSS);
    }

    termine = 0;
    soft_term_requested = 0;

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


HTTraQt::HTTraQt(QWidget* parent, Qt::WindowFlags flags)
    : QMainWindow(parent, flags), reloginQueue([this](bool paused) {
    if (global_opt != NULL) {
        hts_setpause(global_opt, paused ? 1 : 0);
    }
})
{
    setupUi(this);

    mainWidget = this;

    currentAppDir = qApp->applicationDirPath();

    currentLang = "English";

    _singular = new QSharedMemory("HTTraQt", this);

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

    // flag de termination

    termine = 0;
    process = NULL;
    shell_terminated = 0;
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

    initOptions();

    readSettings(true); // global settings

    createActions();
    createStatusBar();

    createTrayIcon();

    // Without catalogs the built-in English is expected, so only a failed catalog load is an error.
    if (getLangTable() == false && !catalogs.isEmpty()) {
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

#if 0

    if(checkInstanceRuns() == true) {
        int res = QMessageBox::question(0, "Warning", "Application already running\nDo you want to continue?", QMessageBox::Yes | QMessageBox::No);

        if (res == QMessageBox::No) {
            exit(-1);
        }
    }

#endif
    setLangGUI();

    activatePage(0);
}


// void HTTraQt::resizeTabs(QResizeEvent* se)
// {
//     qDebug() << "resize";
// }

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

    // The last poll can be one tick old, and the end page needs the final error count.
    mutex.lock();
    pollEngine();
    mutex.unlock();

    if (global_opt != NULL) {
        hts_free_opt(global_opt);
        global_opt = NULL;
    }

    if (!loginFilesToDrop.isEmpty()) {
        const QStringList failed = forgetLoginFiles(loginFilesToDrop, cookiesToDrop, &bundlesToDrop);
        dropBundleSuffixes(loginFilesToDrop, bundlesToDrop);
        loginFilesToDrop.clear();
        cookiesToDrop.clear();
        bundlesToDrop.clear();
        warnNotSaved(this, failed);
    }

    // As in WinHTTrack, the title says how the mirror ended.
    showEndTitle(end);

    // The final page keeps the log in view once the mirror is over.
    ProgressTab *progress = static_cast<ProgressTab*>(widgets[4]);
    progress->showLog();
    progress->moveLogPages(progress->tabWidget, (static_cast<FinalTab*>(widgets[5]))->logTabs);

    (static_cast<FinalTab*>(widgets[5]))->showEndState(end, message, reason);
    notifyMirrorEnd(end);
    buttonsWidget->onNext(); // to log page
    onEndMirror();

    timerProgressUpdate->stop();
    timerDirRefresh->stop();

    /* Aborted mirror or finished? */
    // The lock makes the next run preselect "Continue interrupted download", so losing it is only a warning.
    if (!markInterrupted(currentProjectDir(), mirrorEndResumable(end))) {
        qWarning() << "cannot write the interrupted.lock of" << currentProjectDir();
    }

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
        //         currentWorkDir = QDir::homePath() + "/My Web Sites";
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
    //     SInfo.ask_refresh = 0;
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
    SInfo.stat_warnings = 0;
    SInfo.stat_infos = 0;
    SInfo.stat_timestart = mtime_local();
    SInfo.stat_back = 0;
}


// reprise possible?
bool HTTraQt::checkContinue(bool msg)
{
    QString projectDir;
    projectDir =  currentWorkDir + "/" + currentProject + "/";

    if (QFile::exists(projectDir + "hts-cache/new.zip")  ||
            ((QFile::exists(projectDir + "hts-cache/new.dat")) && (QFile::exists(projectDir + "hts-cache/new.ndx")))) {  // il existe déja un cache précédent.. renommer
        return true;
    }

    if (QFile::exists(projectDir + "hts-cache/old.zip") ||
            ((QFile::exists(projectDir + "hts-cache/old.dat")) && (QFile::exists(projectDir + "hts-cache/old.ndx")))) {  // il existe déja un ancien cache précédent.. renommer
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

    //     endInProgress();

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

void HTTraQt::contextMenuEvent(QContextMenuEvent *)
{
#if 0
    QMenu* contextMenu = new QMenu("boo", this);
    Q_CHECK_PTR(contextMenu);
    QString caption = QString("<font color=darkblue><u><b>"
                              "Context Menu</b></u></font>");
    //caption->setAlignment( Qt::AlignCenter );
    // contextMenu->setTitle( "boo" );
    contextMenu->addMenu(QString("&New"));            //,  SLOT(news()), QKeySequence(Qt::CTRL+Qt::Key_N) );
    contextMenu->addMenu(QString("&Open..."));            //, this, SLOT(open()), CTRL+Key_O );
    contextMenu->addMenu(QString("&Save"));            //, this, SLOT(save()), CTRL+Key_S );

    QMenu *submenu = new QMenu(this);
    Q_CHECK_PTR(submenu);
    submenu->addMenu(QString("&Print to printer"));            //, this, SLOT(printer()) );
    submenu->addMenu(QString("Print to &file"));            //, this, SLOT(file()) );
    submenu->addMenu(QString("Print to fa&x"));            //, this, SLOT(fax()) );
    contextMenu->addMenu(QString("&Print"));            //, submenu );
    contextMenu->exec(QCursor::pos());
    delete contextMenu;
#endif
}


void HTTraQt::displayProgressMsg()
{
    QByteArray msg;
    QString result;
    //   QProcess* actualP = NULL;

    process->setReadChannel(QProcess::StandardError);
    msg = process->readAllStandardError();
    //     if ( msg.length() > 1 ) {
    result = msg.data();
    //       actualP = process;
    //     qDebug() << "displayProgressMsg:" << result ;
    //     }

    //   if ( result.length() < 1 )
    //     return;
}

void HTTraQt::displayOutputMsg()
{
    QString line;

    process->setReadChannel(QProcess::StandardOutput);

    while (process->canReadLine()) {
        line = process->readLine().trimmed();
    }

    //     qDebug() << "displayOutputMsg:" << line ;
}


void HTTraQt::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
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

    //     saveProjAct->setShortcut ( tr ( "Ctrl+S" ) );
    //     saveProjAct->setStatusTip(translate("Save project"));
    //     connect(saveProjAct, SIGNAL(triggered()), this, SLOT(saveProject()));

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

    //     resetOptToDefAct->setShortcut ( tr ( "Ctrl+R" ) );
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

    //     exitAct->setShortcut ( tr ( "Ctrl+X" ) );
    connect(exitAct, SIGNAL(triggered()), this, SLOT(quit()));

    connect(saveOptAsAct, SIGNAL(triggered()), this, SLOT(saveOptionsAs()));
    //     connect(langPrefAct, SIGNAL(triggered()), this, SLOT(langPreference()));

#ifndef Q_OS_MACOS
    modifyOptAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M)); // Cmd+M is Minimize on macOS
#endif
    connect(modifyOptAct, SIGNAL(triggered()), this, SLOT(modifyOptions()));

    //     pauseOptAct->setShortcut ( tr ( "Ctrl+P" ) );
    connect(pauseOptAct, SIGNAL(triggered()), this, SLOT(pauseTransfer()));

    connect(viewLogAct, SIGNAL(triggered()), this, SLOT(viewLog()));

    connect(viewErrLogAct, SIGNAL(triggered()), this, SLOT(viewErrorLog()));

    connect(viewTransferAct, SIGNAL(triggered()), this, SLOT(viewTransfers()));

    //     hideAct->setShortcut ( tr ( "Ctrl+H" ) );
    connect(hideAct, SIGNAL(triggered()), this, SLOT(hideWindow()));

    restAct = new QAction(translate(_OPEN), this);
    //     restAct->setStatusTip(translate(_RESTORE));
    connect(restAct, SIGNAL(triggered()), this, SLOT(restoreWindow()));

    trayExitAct = new QAction(translate(_EXIT), this);
    trayExitAct->setObjectName("trayExitAct");
    connect(trayExitAct, &QAction::triggered, this, &HTTraQt::trayExit);

    //     winStatusAct->setStatusTip(translate("Status Bar"));
    //     connect(winStatusAct, SIGNAL(triggered()), this, SLOT(windowStatusBar()));

    //     checkAct->setShortcut ( tr ( "Ctrl+U" ) );
    connect(checkAct, SIGNAL(triggered()), this, SLOT(checkUpdates()));

    connect(contentAct, SIGNAL(triggered()), this, SLOT(contens()));

    connect(stepByStepAct, SIGNAL(triggered()), this, SLOT(stepByStep()));

    //     aboutAct->setShortcut ( tr ( "Ctrl+A" ) );
    connect(aboutAct, SIGNAL(triggered()), this, SLOT(about()));

    connect(aboutQtAct, SIGNAL(triggered()), this, SLOT(aboutQt()));
}


void HTTraQt::createTrayIcon()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        hideAct->setEnabled(false);
        return;
    }

    QApplication::setQuitOnLastWindowClosed(false);

    trayIconMenu = new QMenu(this);

    trayIconMenu->addAction(restAct);
    trayIconMenu->addSeparator();

    trayIconMenu->addAction(modifyOptAct);
    trayIconMenu->addAction(viewLogAct);
    trayIconMenu->addAction(viewErrLogAct); // view err log
    trayIconMenu->addSeparator();

    trayIconMenu->addAction(pauseOptAct); // pause
    trayIconMenu->addAction(aboutAct); // about
    trayIconMenu->addAction(trayExitAct);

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
            //             qDebug() << "trigger";
            break;

        case QSystemTrayIcon::DoubleClick:
            //             qDebug() << "double";
            emit restoreWindow();
            //          iconComboBox->setCurrentIndex((iconComboBox->currentIndex() + 1)
            //                                        % iconComboBox->count());
            break;

        case QSystemTrayIcon::MiddleClick:
            //             qDebug() << "middle";
            //          showMessage();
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
}


void HTTraQt::sessionEnding()
{
    writeGUISettings(); // the session may end the program without a close event

    if (mirrorStoppable(global_opt, termine != 0, soft_term_requested != 0)) {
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


void HTTraQt::newProject()
{
    // As in WinHTTrack, a window where no project name was chosen yet is reused.
    if (!projectChosen) {
        static_cast<NewProjTab*>(widgets[1])->clearEntry();
        activatePage(0);
        return;
    }

    QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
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

    // A window past the project page already holds a project, so this one opens in a new window.
    if (currentTab >= 2) {
        if (QDir::cleanPath(project->dir()) == QDir::cleanPath(currentProjectDir())) {
            return true;
        }

        return QProcess::startDetached(QCoreApplication::applicationFilePath(), QStringList(path));
    }

    (static_cast<NewProjTab*>(widgets[1]))->showProject(*project);
    activatePage(1);
    activatePage(2);
    return true;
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
    setWindowTitle(endLine(mirrorEndTitleId(end)));
}


void HTTraQt::showProjectTitle()
{
    setWindowTitle(QString(PROGRAM_NAME) + " v." + HTTQTVERSION + " , " + translate(_PROJ) + ": " + currentProject);
}


void HTTraQt::restartWizard()
{
    static_cast<NewProjTab*>(widgets[1])->clearEntry();
    static_cast<OptionsTab*>(widgets[2])->comboAction->setCurrentIndex(0);
    static_cast<ConfirmTab*>(widgets[3])->radioStart->setChecked(true);

    wizardRestarted = true;
    projectChosen = false;
    wizardOptionsDir.clear();
    actionProject.clear();
    optionsLoaded = false;
    initOptions();
    readSettings(true);

    activatePage(0);
}


void HTTraQt::rememberProject()
{
    const ProjectRef project{currentWorkDir, currentProject};

    if (!writeProjectFile(project)) {
        qWarning() << "cannot write" << project.whtt();
        return;
    }

    QSettings s = userSettings();
    s.setValue("RecentProjects", addRecentProject(s.value("RecentProjects").toStringList(), QDir::cleanPath(project.whtt()), 4));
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
        QDesktopServices::openUrl(QUrl::fromLocalFile(info.filePath()));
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
    optionsLoaded = true;
}


bool HTTraQt::checkInstanceRuns()
{
    if(_singular->attach(QSharedMemory::ReadOnly)) {
        //         _singular->detach();
        return false;
    }

    if(_singular->create(1)) {
        return true;
    }

    return false;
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

    requestStop(global_opt, soft_term_requested);
}


void HTTraQt::addDroppedUrls(const QStringList &urls)
{
    if (MessageBox::exec(this, translate(_QUEST), translate(_ADDURLQ) + urls.join("\n"),
                         QMessageBox::Question) != QMessageBox::Yes) {
        return;
    }

    auto liveOpt = [this]() {
        return mirrorStoppable(global_opt, termine != 0, soft_term_requested != 0) ? global_opt : NULL;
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
        MessageBox::exec(this, translate(_ERR), translate(_NOBROWSER).arg(url.toDisplayString()), QMessageBox::Warning);
    }
}


void HTTraQt::openHelp(const QUrl &url)
{
    if (!urlOpener(url)) {
        MessageBox::exec(this, translate(_ERR), translate(_NOHELP), QMessageBox::Warning);
    }
}


void HTTraQt::stepByStep()
{
    // HTTraQt copies WinHTTrack, so the guide shows its text.
    openHelp(helpUrl(helpDirs, helpGuidePage));
}


void HTTraQt::createStatusBar()
{
    statusBar()->showMessage(translate(_READY), 2000);
}


void HTTraQt::getOptions()
{
    if (currentProjectDir() == wizardOptionsDir) {
        return;
    }

    wizardOptionsDir = currentProjectDir();
    currentOptionsFile = projectProfile(currentProjectDir());

    // As in WinHTTrack, a project's own profile wins, and a new project keeps the options loaded from a file.
    if (currentOptionsFile.length() > 0) {
        readSettings(false); // project
        optionsLoaded = false;
    } else if (!optionsLoaded) {
        readSettings(true); // global
    }
}


void HTTraQt::writeGUISettings(void)
{
    QSettings s = userSettings();
    s.setValue("geometry", saveGeometry());
    s.setValue("WorkDir", currentWorkDir);
    s.setValue("LANGUAGE", currentLang);
    s.setValue("LASTPROJ", currentProject);
    // qDebug() << "writeGUISettings";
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

    currentLang = s.value("LANGUAGE").toString();
    currentProject = s.value("LASTPROJ").toString();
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


void HTTraQt::onCancelAll()
{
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
            currentTab = 0;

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
            //             qDebug() << "seite 1: " << currentWorkDir;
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

            //actions
            browseAct->setEnabled(false);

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

            (static_cast<ConfirmTab*>(widgets[3]))->labelHH->clear(); // HH
            (static_cast<ConfirmTab*>(widgets[3]))->labelMM->clear(); // MM
            (static_cast<ConfirmTab*>(widgets[3]))->labelSS->clear(); // SS

            currentTab = 3;

            getMainOptionsFromGUI();

            // check current action, if
            QString prDir;
            prDir =  currentWorkDir + "/" + currentProject + "/";

            //actions
            browseAct->setEnabled(false);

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
            const QStringList dropped = droppedScanWords(rules);

            if (!dropped.isEmpty()
                    && MessageBox::exec(this, translate(_QUEST), translate(_RULES_DROPPED) + "\n    " + dropped.join("\n    ")
                                        + "\n\n" + translate(_START_ANYWAY), QMessageBox::Question) != QMessageBox::Yes) {
                return;
            }

            if (userStructureDropped()
                    && MessageBox::exec(this, translate(_QUEST), translate(_USERDEF_DROPPED) + "\n\n" + translate(_START_ANYWAY), QMessageBox::Question) != QMessageBox::Yes) {
                return;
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

            menuPreferences->setEnabled(true);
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


HTTraQt::~HTTraQt()
{
    if(_singular->isAttached()) {
        _singular->detach();
    }
}


void HTTraQt::viewLog()
{
    showLogWindow(false);
}


void HTTraQt::viewErrorLog()
{
    showLogWindow(true);
}


void HTTraQt::notifyMirrorEnd(MirrorEnd end)
{
    if (!endNoticeAct->isChecked()) {
        return;
    }

    QApplication::beep();
    QApplication::alert(this);

    if (trayIcon != nullptr && trayIcon->isVisible()) {
        trayIcon->showMessage(PROGRAM_NAME, endLine(mirrorEndTextId(end)));
    }
}


void HTTraQt::showLogWindow(bool errors)
{
    const QString dir = currentWorkDir + "/" + currentProject;

    if (QFile::exists(dir + "/hts-log.txt") || QFile::exists(dir + "/hts-err.txt")) {
        LogDialog *dialog = new LogDialog(dir, errors, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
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
    //     exitAct->setStatusTip ( tr ( "Exit" ) );

    menuPreferences->setTitle(translate(_PREF));
    //     menuPreferences->setStyleSheet(sSheet);
    translateActions(loadDefOptAct, _LOADDEF);
    //     loadDefOptAct->setStatusTip ( tr ( "Load default options" ) );

    translateActions(saveOptAct, _SAVEDEF);
    //     saveOptAct->setStatusTip ( tr ( "Save default options" ) );

    translateActions(resetOptToDefAct, _RESETTODEF);
    //     resetOptToDefAct->setStatusTip ( tr ( "Reset to default options" ) );
    translateActions(endNoticeAct, _END_NOTICE);

    translateActions(loadOptAct,  _LOADOPT);
    //     loadOptAct->setStatusTip ( tr ( "Load options..." ) );

    //     translateActions(recentAct, "Recent file");
    //     recentAct->setStatusTip ( tr ( "Recent file" ) );

    translateActions(saveOptAsAct, _SAVEOPTAS);
    //     saveOptAsAct->setStatusTip ( tr ( "Save options as..." ) );
    langMenu->setTitle(translate(_LANGPREF));

    menuMirror->setTitle(translate(_MIRROR));
    // menuMirror->setStyleSheet(sSheet);
    translateActions(modifyOptAct, _MODIFYOPT);
    //     modifyOptAct->setStatusTip ( tr ( "Modify options" ) );

    pauseOptAct->setCheckable(true);
    translateActions(pauseOptAct, _PAUSETRANSF);
    //     pauseOptAct->setStatusTip ( tr ( "Pause transfer" ) );

    menuLog->setTitle(translate(_LOG));
    //     menuLog->setStyleSheet(sSheet);
    translateActions(viewLogAct, _VIEW_LOG);
    //     viewLogAct->setStatusTip ( translate("View log" ) );

    translateActions(viewErrLogAct, _VIEWERRLOG);
    translateActions(viewTransferAct, _VIEWFILETRANSFERS);
    //     viewErrLogAct->setStatusTip ( tr ( "View error log" ) );

    menuWindow->setTitle(translate(_WINDOW));
    //  menuWindow->setStyleSheet(sSheet);
    translateActions(hideAct, _HIDE);
    translateActions(restAct, _OPEN);
    translateActions(trayExitAct, _EXIT);
    //     hideAct->setStatusTip ( tr ( "Hide" ) );

    menuHelp->setTitle(translate(_HELP));
    //     menuHelp->setStyleSheet(sSheet);
    translateActions(checkAct, _CHECK_UPDATES);
    translateActions(stepByStepAct, _STEPBYSTEP);
    translateActions(contentAct, _CONTENTS);
    translateActions(aboutAct, _ABOUTPROG);
    translateActions(aboutQtAct, _ABOUTQT);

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
    AboutDialog *ad;
    ad = new AboutDialog(this);

    ad->exec();
    delete ad;
}


// modifs RX 10/10/98: gestion des ,
QString HTTraQt::change(char* chaine, char c)
{
    int comma = 1;
    int first = 1;
    QString chaine1;

    for (int i = 0; i < (int) strlen(chaine); i++) {
        switch (chaine[i]) {
            case 10:
            case 13:
            case 9:
            case ' ':
            case ',':
                comma = 1;
                break;

            default:

                if (comma) {
                    if (!first) {
                        chaine1 += ' ';
                    } else {
                        first = 0;
                    }

                    chaine1  += c;

                    comma = 0;
                }

                chaine1 += chaine[i];

                break;
        }
    }

    return chaine1;
}


void HTTraQt::getMainOptionsFromGUI()
{
    QString str;
    QStringList sList;

    // str = firstWidget->label1027->currentText();
    // SetProfileString(mainOptions, "Category", str);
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
    QStringList sList;

    readSettings(true);
    // GetProfileString(mainOptions, "Category", str);
    //   str = firstWidget->label1027->Text();
    GetProfile("CurrentUrl", str);
    str.replace(" ", "\n");

    (static_cast<OptionsTab*>(widgets[2]))->textEdit->setPlainText(str);

    str = translate((static_cast<OptionsTab*>(widgets[2]))->comb01);
    sList = str.split("\n");

    GetProfile("CurrentURLList", str);
    (static_cast<OptionsTab*>(widgets[2]))->label1286->setText(str);
}


bool HTTraQt::RemoveEmptyDir(QString path)
{
    int ans = MessageBox::exec(this, translate(_REMOVE), translate(_SURE), QMessageBox::Question);

    if (ans == QMessageBox::No) {
        return false;
    }

    QDirIterator it(path, QDirIterator::Subdirectories);

    while (it.hasNext()) {
        QString n = it.next();

        if (n == "." || n == "..") {
            continue;
        }

        QString fullPath = path + "/" + n;

        QDir subd(fullPath);

        if (subd.rmdir(fullPath) == false) {
            MessageBox::exec(this, translate(_ERR), translate(_ANYDIRNOTEMPTY), QMessageBox::Warning);

            return false;
        }
    }

    QStringList names;

    QString maske = path + "/*.*";
    QDir d(path);
    names = d.entryList(QStringList("*.*"));

    for (QStringList::Iterator ist = names.begin(); ist != names.end(); ++ist) {
        if (*ist == "." || *ist == "..") {   // is dir
            continue;
        } else {
            d.remove(path + "/" + (*ist));
        }
    }

    if (d.remove(maske) == true) {
        d.rmdir(path);
    }

#ifdef WIN32
    QDir::setCurrent("C:\\");

#else
    QString home = QDir::homePath();

    QDir::setCurrent(home);

#endif

    return true;
}

