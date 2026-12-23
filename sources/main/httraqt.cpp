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
#include <QFileDialog>
#include <QIcon>
#include <QTreeView>
// #include <QSound>


#include <QSessionManager>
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
#include "includes/wini.h"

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
#include "includes/resourcedirs.h"
#include "includes/LogDialog.h"
#include "includes/projectfiles.h"
#include "includes/engineinfo.h"
#include "includes/LinkDialog.h"
#ifdef HTTRAQT_HAVE_RELOGIN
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

    if (mainWidget->programStyleSheet.length() > 0) {
        msgBox->setStyleSheet(mainWidget->programStyleSheet);
    }

    ret = msgBox->exec();

    delete msgBox;

    return ret;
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


void HTTraQt::writeLoginBundles()
{
#ifdef HTTRAQT_HAVE_BUNDLES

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

#endif
}


void HTTraQt::updateBundleDir()
{
#ifdef HTTRAQT_HAVE_BUNDLES
    bundleDir = loginBundleDir(currentProjectDir());
#else
    bundleDir.clear();
#endif
}


#ifdef HTTRAQT_HAVE_RELOGIN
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

    const int ans = MessageBox::exec(this, translate(_QUEST),
                                     translate(_RELOGIN_ASK) + "\n\n" + loginSafeUrl(request.open), QMessageBox::Question);

    // A stop or the end of the mirror while the question was open has dropped this login wall.
    if (generation != reloginGeneration) {
        return;
    }

    if (ans != QMessageBox::Yes) {
        hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s declined. The crawl goes on.", bundle.constData());
        nextRelogin();
        return;
    }

    BrowserLoginWindow *win = new BrowserLoginWindow(request.open, translate(_LOGIN_BROWSER), translate(_LOGIN_DONE),
            translate(_LOGIN_TLS_ERROR), translate(_LOGIN_BROWSER_DIED), translate(_HELP),
            helpUrl(helpDirs, "login.html#httraqt"), this);
    win->setAttribute(Qt::WA_DeleteOnClose);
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
    reloginTimer = new QTimer(this);
    connect(reloginTimer, &QTimer::timeout, this, [this, bundle, before, generation]() {
        if (generation != reloginGeneration) {
            return;
        }

        unsigned int done = 0;
        char why[256] = "";
        const bool loaded = hts_reload_status(global_opt, &done, why, sizeof(why));

        if (done == before) {
            return;
        }

        reloginTimer->stop();
        reloginTimer->deleteLater();
        reloginTimer = NULL;

        if (loaded) {
            hts_log_print(global_opt, LOG_NOTICE, "New login for bundle %s loaded. The crawl resumes.", bundle.constData());
        } else {
            hts_log_print(global_opt, LOG_WARNING, "New login for bundle %s did not load (%s). The crawl resumes anyway.",
                          bundle.constData(), why);
        }

        nextRelogin();
    });
    reloginTimer->start(100);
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
    writeLoginBundles();
    updateBundleDir();
    reloginQueue.open();
#ifdef HTTRAQT_HAVE_RELOGIN
    reloginOn = !bundleDir.isEmpty() && hts_has_feature("challenge-hook") && hts_has_feature("live-login")
                && hts_has_feature("bundle-login") && hts_has_feature("challenge-target");
#endif
    m_todo = (static_cast<OptionsTab*>(widgets[2]))->comboAction->currentIndex();

    prepareCookiesJar();
    cmdOpt = cmdArgumentsOptions(m_todo);
#ifdef HTTRACK_VERSION_NUMBER
    liveApplied = liveOptionArgs();
#endif

    writeSettings(false);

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

    {
        QString projectDir;
        projectDir =  currentWorkDir + "/" + currentProject + "/";

        // on efface le doit.log, pour annuler les parametres anciens et en redéfinir de nouveaux
        // c'est ici une logique qui diffère de la version en ligne de commande
        if (QFile::exists(projectDir + "hts-cache/new.zip") || QFile::exists(projectDir + "hts-cache/new.ndx")) {    // un cache est présent
            QFile fl(projectDir + "hts-cache/doit.log");

            if (fl.exists()) {
                fl.remove();
            }

            if (fl.open(QFile::WriteOnly) == true) {
                fl.close();
            }
        }
    }


    termine = 0;
    termine_requested = 0;
    soft_term_requested = 0;

    // Only the GUI thread creates and frees global_opt, so its timers never see a freed one.
    hts_init();
    global_opt = hts_create_opt();

    ProgressTab *progress = static_cast<ProgressTab*>(widgets[4]);
    progress->moveLogPages((static_cast<FinalTab*>(widgets[5]))->logTabs, progress->tabWidget);
    progress->clearLog();
#ifdef HTTRACK_VERSION_NUMBER
    installEngineLogHooks(global_opt, &engineLog);
#endif

    timerProgressUpdate->start(1000); //progress tab ones per second to update

    timerDirRefresh->start(10000); // ones per 10 seconds


    mth = new MyThread;

    connect(mth, SIGNAL(finished ()), this, SLOT(threadFinished()));

    mth->start();
}


void HTTraQt::refreshDirModel()
{
    dModel.setRootPath(currentWorkDir);
    statusBar()->showMessage("Update dir list", 1000);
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


    QFont sysFont = qApp->font();

    fontSize = sysFont.pointSize();

    mth = NULL;

    readGUISettings();

    mainpix = new QPixmap(":/icons/line.png");
    *mainpix = mainpix->scaled(479, 100);

    QPainter painterPix(mainpix);
    painterPix.drawPixmap(25, 5, QPixmap(":/icons/pump.png"));
    painterPix.drawPixmap(122, 78, QPixmap(":/icons/opensource.png"));
    painterPix.drawPixmap(142, 17, QPixmap(":/icons/name.png"));

    mainicon = new QPixmap(100, 100);
    mainicon->fill(Qt::transparent);
    QPainter painterIcon(mainicon);
    painterIcon.drawPixmap(25, 5, QPixmap(":/icons/pump.png"));
    programStyleSheet = QString().asprintf("font-size: %dpt", fontSize);

    if ( fontSize == -1) {
        fontSize = sysFont.pixelSize();
        programStyleSheet = QString().asprintf("font-size: %dpx", fontSize);
    }

    if (programStyleSheet.length() > 0) {
        setStyleSheet(programStyleSheet);
    }

    // Before the language check, whose message box blocks until it is closed.
    if (!helpUrl(helpDirs, "index.html").isLocalFile()) {
        qWarning("httraqt: no local help pages found");
    }

    if (readLangDir() == false) {
        qWarning("httraqt: no language catalog found");
        MessageBox::exec(this, translate(_ERR),
                         "Directory with other languages not found\nDefault GUI language is english", QMessageBox::Critical);
    }

    currentTab = 0;

    groupMain->setFont(sysFont);
    groupButtons->setFont(sysFont);
    dirView->setFont(sysFont);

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

    setFontForWidgets();

    timerProgressUpdate = new QTimer(this);
    timerDirRefresh =  new QTimer(this);

    connect(timerProgressUpdate, SIGNAL(timeout()), widgets[4], SLOT(update()));
    connect(timerDirRefresh, SIGNAL(timeout()), this, SLOT(refreshDirModel()));

    // A log-off or shutdown stops the mirror, so that the engine marks it as interrupted.
    connect(qApp, &QGuiApplication::commitDataRequest, this, [this](QSessionManager &) {
        if (mirrorStoppable(global_opt, termine != 0, soft_term_requested != 0)) {
            onStopAll();
        }
    });

    // flag de termination

    termine = 0;
    process = NULL;
    termine_requested = 0;
    shell_terminated = 0;
    soft_term_requested = 0;

    setWindowIcon(QIcon(*mainicon));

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

    initOptions();

    readSettings(true); // global settings

    statusBar()->showMessage("Current directory: " + currentWorkDir);

    createActions();
    createToolBars();
    createStatusBar();

    createTrayIcon();

    if (getLangTable() == false) {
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

void HTTraQt::setFontForWidgets()
{
    buttonsWidget->setStyleSheet(programStyleSheet);

    for (int i = 0; i < 6; i++) {
        widgets[i]->setStyleSheet(programStyleSheet);
    }
}


void HTTraQt::clearStatsBuffer(void)
{
    // SInfo.refresh
    for (int i = 0; i < NStatsBuffer; i++) {
        StatsBuffer[i].strStatus = ""; // etat
        StatsBuffer[i].name = "";  // nom
        StatsBuffer[i].file = "";  // fichier
        StatsBuffer[i].url_sav = "";
        StatsBuffer[i].slot = -1;
        StatsBuffer[i].id = 0;
        StatsBuffer[i].size = 0;
        StatsBuffer[i].sizeTotal = 0;
        StatsBuffer[i].details = "";
    }
}


void HTTraQt::threadFinished(void)
{
    const MirrorEnd end = readMirrorEnd(global_opt, soft_term_requested || termine_requested);
    abortRelogin();

    if (global_opt != NULL) {
        hts_free_opt(global_opt);
        global_opt = NULL;
    }

    // The final page keeps the log in view once the mirror is over.
    ProgressTab *progress = static_cast<ProgressTab*>(widgets[4]);
    progress->showLog();
    progress->moveLogPages(progress->tabWidget, (static_cast<FinalTab*>(widgets[5]))->logTabs);

    (static_cast<FinalTab*>(widgets[5]))->showEndState(end);
    notifyMirrorEnd(end);
    buttonsWidget->onNext(); // to log page
    onEndMirror();

    timerProgressUpdate->stop();
    timerDirRefresh->stop();

    /* Aborted mirror or finished? */
    {
        QString projectDir;
        projectDir =  currentWorkDir + "/" + currentProject + "/";

        // The lock makes the next run preselect "Continue interrupted download".
        if (mirrorEndResumable(end)) {
            QFile fl(projectDir + "hts-cache/interrupted.lock");

            if (fl.open(QFile::WriteOnly) == true) {
                fl.close();
            }
        } else {
            QFile::remove(projectDir + "hts-cache/interrupted.lock");
        }
    }

    delete mth;
    mth = NULL;

    if (quitConfirmed) {
        qApp->quit();
    }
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



void HTTraQt::renameOldToNew()
{
    QString projectDir;
    projectDir =  currentWorkDir + "/" + currentProject + "/";

    if (QFile::exists(projectDir + "hts-cache/old.dat") && QFile::exists(projectDir + "hts-cache/old.ndx")) {
        if (QFile::remove(projectDir + "hts-cache/new.dat") == false) {
            MessageBox::exec(this, translate(_ERR), translate(_ERRDELETING), QMessageBox::Warning);
        }

        if ( QFile::remove(projectDir + "hts-cache/new.ndx") == false) {
            MessageBox::exec(this, translate(_ERR), translate(_ERRDELETING), QMessageBox::Warning);
        }
    }

    if (QFile::remove(projectDir + "hts-cache/new.lst") == false ) {
        MessageBox::exec(this, translate(_ERR), translate(_ERRDELETING), QMessageBox::Warning);
    }

    if (QFile::exists(projectDir + "hts-cache/old.zip")) {
        if (QFile::remove(projectDir + "hts-cache/new.zip") == false ) {
            MessageBox::exec(this, translate(_ERR), translate(_ERRDELETING), QMessageBox::Warning);
        }
    }

    QFile::remove(projectDir + "hts-cache/new.txt");
    QFile::rename(projectDir + "hts-cache/old.zip", projectDir + "hts-cache/new.zip");
    QFile::rename(projectDir + "hts-cache/old.dat", projectDir + "hts-cache/new.dat");
    QFile::rename(projectDir + "hts-cache/old.ndx", projectDir + "hts-cache/new.ndx");
    QFile::rename(projectDir + "hts-cache/old.lst", projectDir + "hts-cache/new.lst");
    QFile::rename(projectDir + "hts-cache/old.txt", projectDir + "hts-cache/new.txt");
}


QString HTTraQt::sizeToText(long long int s)
{
    QString t;

    if (s < 0) {
        return QString(" size is wrong!");
    }

    if (s > 1024 && s < 1024 * 1024) {
        t = QString::number(s / 1024) + " kB";
    } else if (s > (1024 * 1024)) {
        t = QString::number(s / (1024 * 1024)) + " MB";
    } else {
        t = QString::number(s / 1024) + " B";
    }

    return t;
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
    //     newProjAct->setShortcut ( tr ( "Ctrl+N" ) );
    newProjAct->setStatusTip(translate(_OPENGUI));
    connect(newProjAct, SIGNAL(triggered()), this, SLOT(newProject()));

    connect(openProjAct, SIGNAL(triggered()), this, SLOT(openProject()));

    //     saveProjAct->setShortcut ( tr ( "Ctrl+S" ) );
    //     saveProjAct->setStatusTip(translate("Save project"));
    //     connect(saveProjAct, SIGNAL(triggered()), this, SLOT(saveProject()));

    connect(delProjAct, SIGNAL(triggered()), this, SLOT(deleteProject()));


    browseAct->setShortcut ( tr ( "Ctrl+B" ) );
    browseAct->setStatusTip(translate(_BROWSEEXISTS));
    connect(browseAct, SIGNAL(triggered()), this, SLOT(browseSites()));

    //     loadDefOptAct->setShortcut ( tr ( "Ctrl+L" ) );
    loadDefOptAct->setStatusTip(translate(_LOADDEF));
    connect(loadDefOptAct, SIGNAL(triggered()), this, SLOT(loadDefaultOptions()));

    saveOptAct->setStatusTip(translate(_SAVEDEF));
    connect(saveOptAct, SIGNAL(triggered()), this, SLOT(saveDefaultOptions()));

    //     resetOptToDefAct->setShortcut ( tr ( "Ctrl+R" ) );
    resetOptToDefAct->setStatusTip(translate(_RESETTODEF));
    connect(resetOptToDefAct, SIGNAL(triggered()), this, SLOT(resetToDefault()));

    connect(endNoticeAct, &QAction::toggled, this, [](bool on) {
        QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt").setValue("EndNotice", on);
    });

    loadOptAct->setStatusTip(translate(_LOADOPT));
    connect(loadOptAct, SIGNAL(triggered()), this, SLOT(loadOptionsFromFile()));

    recentMenu = new QMenu(this);
    menuFile->insertMenu(exitAct, recentMenu);
    menuFile->insertSeparator(exitAct);
    connect(recentMenu, SIGNAL(triggered(QAction*)), this, SLOT(openRecent(QAction*)));
    rebuildRecentMenu();

    //     exitAct->setShortcut ( tr ( "Ctrl+X" ) );
    exitAct->setStatusTip(translate(_EXIT));
    connect(exitAct, SIGNAL(triggered()), this, SLOT(quit()));

    saveOptAsAct->setStatusTip(translate(_SAVEOPTAS));
    connect(saveOptAsAct, SIGNAL(triggered()), this, SLOT(saveOptionsAs()));

    //     selectFontAct->setStatusTip(translate(_SEL_FONT));
    //     connect(selectFontAct, SIGNAL(triggered()), this, SLOT(selectFontSize()));

    // fontSizePrefAct->setStatusTip(translate(_SEL_FONT));
    langPrefAct->setStatusTip(translate(_LANGPREF));
    //     fontPrefAct->setStatusTip(translate(_SEL_FONT));
    //     connect(langPrefAct, SIGNAL(triggered()), this, SLOT(langPreference()));

    //     modifyOptAct->setShortcut ( tr ( "Ctrl+M" ) );
    modifyOptAct->setStatusTip(translate(_MODIFYOPT));
    connect(modifyOptAct, SIGNAL(triggered()), this, SLOT(modifyOptions()));

    //     pauseOptAct->setShortcut ( tr ( "Ctrl+P" ) );
    pauseOptAct->setStatusTip(translate(_PAUSETRANSF));
    connect(pauseOptAct, SIGNAL(triggered()), this, SLOT(pauseTransfer()));

    viewLogAct->setStatusTip(translate(_VIEW_LOG));
    connect(viewLogAct, SIGNAL(triggered()), this, SLOT(viewLog()));

    viewErrLogAct->setStatusTip(translate(_VIEWERRLOG));
    connect(viewErrLogAct, SIGNAL(triggered()), this, SLOT(viewErrorLog()));

    viewTransferAct->setStatusTip(translate(_VIEWFILETRANSFERS));
    connect(viewTransferAct, SIGNAL(triggered()), this, SLOT(viewTransfers()));

    //     hideAct->setShortcut ( tr ( "Ctrl+H" ) );
    hideAct->setStatusTip(translate(_HIDE));
    connect(hideAct, SIGNAL(triggered()), this, SLOT(hideWindow()));

    restAct = new QAction(translate(_OPEN), this);
    //     restAct->setStatusTip(translate(_RESTORE));
    connect(restAct, SIGNAL(triggered()), this, SLOT(restoreWindow()));

    //     winStatusAct->setStatusTip(translate("Status Bar"));
    //     connect(winStatusAct, SIGNAL(triggered()), this, SLOT(windowStatusBar()));

    //     checkAct->setShortcut ( tr ( "Ctrl+U" ) );
    checkAct->setStatusTip(translate(_TOPROJECTPAGE));
    connect(checkAct, SIGNAL(triggered()), this, SLOT(checkUpdates()));

    contentAct->setStatusTip(translate(_CONTENTS));
    connect(contentAct, SIGNAL(triggered()), this, SLOT(contens()));

    stepByStepAct->setStatusTip(translate(_STEPBYSTEP));
    connect(stepByStepAct, SIGNAL(triggered()), this, SLOT(stepByStep()));

    //     aboutAct->setShortcut ( tr ( "Ctrl+A" ) );
    aboutAct->setStatusTip(translate(_ABOUTPROG));
    connect(aboutAct, SIGNAL(triggered()), this, SLOT(about()));

    aboutQtAct->setStatusTip(translate(_ABOUTQT));
    aboutQtAct->setFont(sysFont);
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
    trayIconMenu->addAction(exitAct);

    trayIcon = new QSystemTrayIcon(this);

    connect(trayIcon, SIGNAL(activated(QSystemTrayIcon::ActivationReason)),
            this, SLOT(iconActivated(QSystemTrayIcon::ActivationReason)));

    trayIcon->setContextMenu(trayIconMenu);

    trayIcon->setIcon(QIcon(*mainicon));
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
    // to normal
    trayIcon->hide();
    showNormal();
}


void HTTraQt::newProject()
{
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

    currentWorkDir = project->baseDir;
    currentProject = project->name;
    activatePage(1);
    (static_cast<NewProjTab*>(widgets[1]))->showProject(project->name);
    activatePage(2);
    return true;
}


void HTTraQt::deleteProject()
{
    const QString path = QFileDialog::getOpenFileName(this, QString(translate(_DELPROJ)).remove('&'), currentWorkDir, projectFilter());

    if (path.isEmpty()) {
        return;
    }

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

    QString failed;

    if (!removeProject(*project, &failed)) {
        MessageBox::exec(this, translate(_ERR), translate(_DELETEERR) + "\n" + QDir::toNativeSeparators(failed), QMessageBox::Warning);
    }

    rebuildRecentMenu();

    if (currentTab == 1) {
        activatePage(1);
    }
}


void HTTraQt::rememberProject()
{
    const ProjectRef project{currentWorkDir, currentProject};

    if (!writeProjectFile(project)) {
        qWarning() << "cannot write" << project.whtt();
        return;
    }

    QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
    s.setValue("RecentProjects", addRecentProject(s.value("RecentProjects").toStringList(), QDir::cleanPath(project.whtt()), 4));
    rebuildRecentMenu();
}


void HTTraQt::rebuildRecentMenu()
{
    QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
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
    if (currentTab > 1) {
        const QString name = browseIndex(currentWorkDir, currentProject);

        QDesktopServices::openUrl(QUrl::fromLocalFile(name.isEmpty() ? currentProjectDir() : name));
        return;
    }

    // No project is open yet, so show the index of all projects in the base path the project page shows,
    // or the folder itself when it has no index.
    const QString base = currentTab == 1 ? static_cast<NewProjTab*>(widgets[1])->editBasePath->text() : currentWorkDir;
    const QString top = browseIndex(base, QString());
    QDesktopServices::openUrl(QUrl::fromLocalFile(top.isEmpty() ? base : top));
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


QString HTTraQt::profileCategory(const QString &dir)
{
    QString category = QSettings(projectProfile(dir), WIniFormat).value("Category").toString();
    profile_decode(category);
    return category;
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
    }
}



void HTTraQt::loadOptionsFromFile()
{
    QString fileName = QFileDialog::getOpenFileName(this, translate(_OPENFILE),
                       currentWorkDir, "HTTrack Settings (linprofile.ini winprofile.ini)");

    if (fileName.length() == 0) {
        return;
    }

    QSettings s(fileName, WIniFormat);

    loadOptions(&s);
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
    QString fileName = QFileDialog::getSaveFileName(this, translate(_SAVEFILE),
                       currentWorkDir, "winprofile.ini");

    if (fileName.length() == 0) {
        return;
    }

    QSettings s(fileName, WIniFormat);

    saveOptions(&s, false);
}


void HTTraQt::pauseTransfer()
{
    reloginQueue.setUserPause(pauseOptAct->isChecked());
}


void HTTraQt::onStopAll()
{
    pauseOptAct->setChecked(false);
    abortRelogin();

    // The engine waits for an open question, so answer it.
    for (LinkDialog *d : findChildren<LinkDialog *>()) {
        d->reject();
    }

    if (requestStop(global_opt, soft_term_requested)) {
        termine_requested = 1;
    }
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
    };
    auto done = [this](AddUrlsResult res) {
        reloginQueue.setUserPause(pauseOptAct->isChecked());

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
// normal updates only from repository
void HTTraQt::checkUpdates()
{
    QDesktopServices::openUrl(updateUrl(currentLang));
}


void HTTraQt::contens()
{
    QDesktopServices::openUrl(helpUrl(helpDirs, "index.html"));
}


void HTTraQt::stepByStep()
{
    // HTTraQt copies WinHTTrack, so the guide shows its text.
    QDesktopServices::openUrl(helpUrl(helpDirs, "guide.html#win"));
}


void HTTraQt::createToolBars()
{
    //     fileToolBar()->addToolBar(translate("File"));
    //     fileToolBar->addAction(newLetterAct);
    //     fileToolBar->addAction(saveAct);
    //     fileToolBar->addAction(printAct);
    //
    //     editToolBar = addToolBar(translate("Edit"));
    //     editToolBar->addAction(undoAct);
}


void HTTraQt::createStatusBar()
{
    statusBar()->showMessage(translate(_READY), 2000);
}


void HTTraQt::getOptions()
{
    currentOptionsFile = projectProfile(currentProjectDir());

    if (currentOptionsFile.length() > 0) {
        readSettings(false); // project
    } else {
        readSettings(true); // global
    }
}


void HTTraQt::writeGUISettings(void)
{
    QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
    s.setValue("pos", pos());
    s.setValue("size", size());
    s.setValue("WorkDir", currentWorkDir);
    s.setValue("LANGUAGE", currentLang);
    s.setValue("LASTPROJ", currentProject);
    //     s->setValue("FontSize", fontSize);
    //     s->setValue("GUIFont", sysFont);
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


void HTTraQt::writeSettings(bool global)
{
    std::unique_ptr<QSettings> s;
    QString fname;

    if (global == true) {
        s.reset(new QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt"));
        s->setValue("WorkDir", currentWorkDir);
        s->setValue("LANGUAGE", currentLang);
        //                 qDebug() << "writesettings global";
    } else {
        if (currentProject.length() == 0) {
            return;
        }

        fname = currentWorkDir + "/" + currentProject/* + "/hts-cache"*/;
        QDir d(fname);

        if (d.exists() == false) {
            d.mkpath((const QString) fname);
        }

        if (d.mkpath(fname + "/hts-cache") == false) {
            qDebug() << "can not create";
        }

        fname += "/hts-cache/winprofile.ini";
        //         qDebug() << "writesettings local" << fname;
        s.reset(new QSettings(fname, WIniFormat));
    }

    saveOptions(s.get(), global);
}

void HTTraQt::readGUISettings()
{
    QSettings s(QSettings::UserScope, "KarboSoft", "HTTraQt");
    QPoint pos = s.value("pos", QPoint(200, 200)).toPoint();
    QSize size = s.value("size", QSize(840, 640)).toSize();
    resize(size);
    move(pos);

    currentLang = s.value("LANGUAGE").toString();
    currentProject = s.value("LASTPROJ").toString();
    endNoticeAct->setChecked(s.value("EndNotice", false).toBool()); // off by default, because WinHTTrack binds no sound
    sysFont = sysFont.toString();

    int sz = sysFont.pointSize();

    if ( sz == -1) {
        sz = sysFont.pixelSize();
    }

    fontSize = sz;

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
            QSettings g(QSettings::UserScope, "KarboSoft", "HTTraQt");
            currentWorkDir = g.value(QString("WorkDir"), QString(QDir::homePath() + "/My Web Sites")).toString();
        }
    } else {
        fname = projectProfile(currentProjectDir());
    }

    if (fname.length() == 0) { // file not found, global settings
        s.reset(new QSettings(QSettings::UserScope, "KarboSoft", "HTTraQt"));
    } else {
        s.reset(new QSettings(fname, WIniFormat));
    }

    currentOptionsFile = fname;

    loadOptions(s.get());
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
            (static_cast<NewProjTab*>(widgets[1]))->selectProj(currentProject);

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

            QString url;
            GetProfile("CurrentUrl", url);
            (static_cast<OptionsTab*>(widgets[2]))->textEdit->setText(url);

            QString urlFile;
            GetProfile("CurrentURLList", urlFile);
            (static_cast<OptionsTab*>(widgets[2]))->label1286->setText(urlFile);

            if (nProj == false) {
                (static_cast<OptionsTab*>(widgets[2]))->updateLastAction();
                getOptions();
            } else {
                m_todo = 0;
                (static_cast<OptionsTab*>(widgets[2]))->comboAction->setCurrentIndex(m_todo);
                getOptions(); // a project not mirrored yet keeps its saved options
                m_todo = 0;
            }

            // wenn projekt existierte, einlesen von diversen settings und url liste.

            if ((m_todo == LAST_ACTION) || (m_todo == LAST_ACTION - 1)) {
                if (checkContinue(true) == false) {
                    return;
                }
            }

            currentTab = 2;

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
            if (currentTab == 2) {   // prüfe, ob die parameter i.o. sind: aus OptionsTab
                if ((static_cast<OptionsTab*>(widgets[2]))->testIt() == false) {    // die url liste muss vorhanden sein
                    MessageBox::exec(this, translate(_NOURL), translate(_URLNOTCOMP), QMessageBox::Critical);

                    return;
                }
            }

            (static_cast<OptionsTab*>(widgets[2]))->updateLastAction();

            QString url = (static_cast<OptionsTab*>(widgets[2]))->textEdit->toPlainText();
            SetProfile("CurrentUrl", url);

            QString urlFile = (static_cast<OptionsTab*>(widgets[2]))->label1286->text();
            SetProfile("CurrentURLList", urlFile);

            (static_cast<ConfirmTab*>(widgets[3]))->labelHH->clear(); // HH
            (static_cast<ConfirmTab*>(widgets[3]))->labelMM->clear(); // MM
            (static_cast<ConfirmTab*>(widgets[3]))->labelSS->clear(); // SS

            currentTab = 3;

            getMainOptionsFromGUI();
            writeSettings(false); // write project settings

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
            const QString word = refusedLaunchWord(url);

            if (!word.isEmpty()) {
                MessageBox::exec(this, translate(_ERR), translate(_LAUNCH_URL_REFUSED).arg(word), QMessageBox::Critical);
                return;
            }

#ifdef HTTRACK_VERSION_NUMBER
            QString rules;
            GetProfile("WildCardFilters", rules);
            const QStringList dropped = droppedScanWords(rules);

            if (!dropped.isEmpty()
                    && MessageBox::exec(this, translate(_QUEST), translate(_RULES_DROPPED) + "\n    " + dropped.join("\n    ")
                                        + "\n\n" + translate(_START_ANYWAY), QMessageBox::Question) != QMessageBox::Yes) {
                return;
            }
#endif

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
        trayIcon->showMessage(PROGRAM_NAME, translate(mirrorEndTextId(end)).section('\n', 0, 0));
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

#if 0
void HTTraQt::createFontSizeMenu()
{
    fontSizeMenu = menuPreferences->addMenu(translate(_SEL_FONT));
    fsizeGroup = new QActionGroup(this);
    QStringList szList;
    szList << "9" << "10" << "12" << "14" << "16" << "18" << "20";

    foreach(QString entry, szList) {
        QAction *tmpAction = new QAction(entry, fontSizePrefAct);
        tmpAction->setCheckable(true);

        fontSizeMenu->addAction(tmpAction);
        fsizeGroup->addAction(tmpAction);

        if (fontSize == entry.toInt()) {
            tmpAction->setChecked(true);
        }

        actFSizeSelect.push_back(tmpAction);
    }

    connect(fsizeGroup, SIGNAL(triggered(QAction*)), this, SLOT(selectFontSize(QAction*)));
}
#endif



bool HTTraQt::readLangDir()
{
    catalogs = listCatalogs(langRoots(currentAppDir));

    const int at = pickCatalog(catalogs, currentLang, QLocale::system());
    currentLang = at < 0 ? QString("English") : catalogs[at].fileBase;

    langMenu = menuPreferences->addMenu(translate(_LANGUAGE));
    langGroup = new QActionGroup(this);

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


void HTTraQt::selectFontSize(QAction* mnu)
{
    QString lngStr;

    lngStr = mnu->text();
    lngStr.remove(QChar('&'));

    fontSize = lngStr.toInt();

    mnu->setChecked(true);

    int sz = sysFont.pointSize();

    // for lang menu and for fontsize menu

    if ( sz == -1) {
        programStyleSheet = QString().asprintf("font-size: %dpx", fontSize);
    } else {
        programStyleSheet = QString().asprintf("font-size: %dpt", fontSize);
    }


    QString sSheet2 = QString("QMenu { %1; }").arg( programStyleSheet );

    setStyleSheet(programStyleSheet);

    langMenu->setStyleSheet(sSheet2);

    setFontForWidgets();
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

    // A failed load leaves the English texts.
    selectedLang = "en";

    if (at < 0 || !loadTranslation(catalogs[at].engineFile)) {
        return false;
    }

    selectedLang = catalogs[at].iso;
    return true;
}


void HTTraQt::setLangGUI()
{
    (static_cast<StartTab*>(widgets[0]))->translateTab();
    (static_cast<NewProjTab*>(widgets[1]))->translateTab();
    (static_cast<OptionsTab*>(widgets[2]))->translateTab();
    (static_cast<ConfirmTab*>(widgets[3]))->translateTab();
    (static_cast<ProgressTab*>(widgets[4]))->translateTab();
    (static_cast<FinalTab*>(widgets[5]))->translateTab();

    // actions translate
    translateActions();

    rebuildWorkDirView();
}


void HTTraQt::translateActions(QAction* act, int id)
{
    QString tmp;
    QString str = translate(id);
    int posTab;

    if (str.length() == 0) {
        return;
    }

    posTab = str.indexOf('\t');
    tmp = translate(id);

    if (posTab > 0) {
        act->setText(str.left(posTab));
        act->setFont(sysFont);
        act->setShortcut(QKeySequence(str.mid(posTab + 1).trimmed()));
    } else {
        act->setText(tmp);
        act->setFont(sysFont);
    }
}


void HTTraQt::translateActions()
{
    buttonsWidget->translateButtons();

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
    //     translateActions(selectFontAct, _SEL_FONT);
    //     saveOptAsAct->setStatusTip ( tr ( "Save options as..." ) );
    langMenu->setTitle(translate(_LANGPREF));
    //     fontSizeMenu->setTitle(translate(_SEL_FONT));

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
    //     hideAct->setStatusTip ( tr ( "Hide" ) );

    menuHelp->setTitle(translate(_HELP));
    //     menuHelp->setStyleSheet(sSheet);
    translateActions(checkAct, _TOPROJECTPAGE);
    translateActions(stepByStepAct, _STEPBYSTEP);
    translateActions(contentAct, _CONTENTS);
    translateActions(aboutAct, _ABOUTPROG);
}


void HTTraQt::quit()
{
    if (!quitConfirmed) {
        // A tray Exit can confirm while this box is open, and must not press Stop twice.
        if (MessageBox::exec(this, translate(_QUIT), translate(_REALLYQUIT), QMessageBox::Question) == QMessageBox::No
                || quitConfirmed) {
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
    str = (static_cast<OptionsTab*>(widgets[2]))->label1286->text();
    SetProfile("CurrentURLList", str);
}


void HTTraQt::gOptions(bool dialog)
{
    if (mth == NULL ) {
        return;
    }

    OptionsDialog *oDia = nullptr;
    QString rulesBefore, rules;
    GetProfile("WildCardFilters", rulesBefore);
    bool accepted = true;

    if (dialog == true) {
        oDia = new OptionsDialog(this);
        accepted = oDia->exec() == QDialog::Accepted;
    }

    if (global_opt != NULL && accepted) {
        const LiveReport live = applyLiveOptions(global_opt);
        GetProfile("WildCardFilters", rules);
        const bool rulesSent = sendChangedRules(global_opt, rulesBefore, rules);
        QStringList report;

#ifdef HTTRACK_VERSION_NUMBER
        // only words this edit added, because the launch already named the others
        const QStringList dropped = rulesSent ? newDroppedScanWords(rulesBefore, rules) : QStringList();

        if (!dropped.isEmpty()) {
            report << translate(_RULES_DROPPED) + "\n    " + dropped.join("\n    ");
        }
#endif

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

    (static_cast<OptionsTab*>(widgets[2]))->textEdit->setText(str);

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

