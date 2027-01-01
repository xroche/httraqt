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
#include <QSystemTrayIcon>
#include <QApplication>
#include <QWindow>
#include <QMutexLocker>
#include <QMenu>
#include <QMenuBar>
#include <QDir>
#include <QItemSelectionModel>
#include <QFileDialog>
#include <QIcon>
#include <QTreeView>
#include <QHeaderView>
// #include <QSound>


#include <QSessionManager>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QKeyEvent>
#include <QScrollArea>
#include <QPushButton>
#include <QStyle>
#include <QAction>
#include <QActionGroup>
#include <QByteArray>
#include <QChar>
#include <QCoreApplication>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIODevice>
#include <QKeySequence>
#include <QLocale>
#include <QMetaObject>
#include <QMouseEvent>
#include <QPair>
#include <QPoint>
#include <QProcess>
#include <QSettings>
#include <QSize>
#include <QStatusBar>
#include <QMimeData>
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
#include "includes/foldericon.h"
#include "includes/focusring.h"
#include "includes/translator.h"

#include "includes/httraqt.h"
#include "includes/loginbackend.h"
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
#include "includes/announce.h"


class OptionsDialog;

class ProgressTab;


HTTraQt* mainWidget;

using namespace std;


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


void HTTraQt::launch()
{
    // A mirror that ended on its own may have left Pause ticked.
    pauseOptAct->setChecked(false);
    pauseHeld = false;
    writeLoginBundles();
    updateBundleDir();
    reloginQueue.open();
    reloginOn = loginHost->hasBackend() && !bundleDir.isEmpty() && hts_has_feature("challenge-hook") && hts_has_feature("live-login")
                && hts_has_feature("bundle-login") && hts_has_feature("challenge-target");
    m_todo = optionsTab()->comboAction->currentIndex();

    prepareCookiesJar();
    engineArgs = engineArguments(m_todo);
    liveApplied = liveOptionArgs();

    initSInfo();
    clearStatsBuffer(); // the wait for a start hour polls no transfers to replace the last mirror's rows

    // -#u makes the engine wait until this time of day before it starts.
    const QString schedule = confirmTab()->scheduleArgument();

    if (!schedule.isEmpty()) {
        engineArgs << schedule;
    }

    termine = false;
    soft_term_requested = false;
    termine_requested = false;

    // Only the GUI thread creates and frees global_opt, so its timers never see a freed one.
    hts_init();
    global_opt = hts_create_opt();

    ProgressTab *progress = progressTab();
    progress->moveLogPages(finalTab()->logTabs, progress->tabWidget);
    progress->clearLog();
    progress->clearRows(); // else row 0 keeps the last mirror's transfer until the first refresh
    progress->inforun->clear(); // a Stop left "Stopping..." here
    engineLog.resetFailedSummary();
    installEngineLogHooks(global_opt, &engineLog);

    timerProgressUpdate->start(100); // WinHTTrack's refresh rate

    timerDirRefresh->start(10000); // ones per 10 seconds


    mth = QThread::create(httraq_main);

    connect(mth, &QThread::finished, this, &HTTraQt::threadFinished);

    keepAwakeStart();
    mth->start();
    statusBar()->clearMessage(); // the idle text now names the mirror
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


// Gives NoRole to items still on the default role, so a repeat call never moves About or Quit.
static void clearMenuRoles(const QList<QAction *> &actions)
{
    for (QAction *act : actions) {
        if (act->menuRole() == QAction::TextHeuristicRole) {
            act->setMenuRole(QAction::NoRole);
        }

        if (act->menu() != nullptr) {
            clearMenuRoles(act->menu()->actions());
        }
    }
}


void HTTraQt::setMenuRoles()
{
    clearMenuRoles(menuBar()->actions());
    aboutAct->setMenuRole(QAction::AboutRole);
    aboutQtAct->setMenuRole(QAction::AboutQtRole);
    exitAct->setMenuRole(QAction::QuitRole);
    macPrefsAct->setMenuRole(QAction::PreferencesRole);
}


StartTab *HTTraQt::startTab() const
{
    Q_ASSERT(qobject_cast<StartTab *>(widgets[StartPage]));
    return static_cast<StartTab *>(widgets[StartPage]);
}

NewProjTab *HTTraQt::newProjTab() const
{
    Q_ASSERT(qobject_cast<NewProjTab *>(widgets[NewProjPage]));
    return static_cast<NewProjTab *>(widgets[NewProjPage]);
}

OptionsTab *HTTraQt::optionsTab() const
{
    Q_ASSERT(qobject_cast<OptionsTab *>(widgets[OptionsPage]));
    return static_cast<OptionsTab *>(widgets[OptionsPage]);
}

ConfirmTab *HTTraQt::confirmTab() const
{
    Q_ASSERT(qobject_cast<ConfirmTab *>(widgets[ConfirmPage]));
    return static_cast<ConfirmTab *>(widgets[ConfirmPage]);
}

ProgressTab *HTTraQt::progressTab() const
{
    Q_ASSERT(qobject_cast<ProgressTab *>(widgets[ProgressPage]));
    return static_cast<ProgressTab *>(widgets[ProgressPage]);
}

FinalTab *HTTraQt::finalTab() const
{
    Q_ASSERT(qobject_cast<FinalTab *>(widgets[FinalPage]));
    return static_cast<FinalTab *>(widgets[FinalPage]);
}

HTTraQt::HTTraQt(QWidget* parent, Qt::WindowFlags flags)
    : QMainWindow(parent, flags), reloginQueue([this](bool paused) {
    if (global_opt != nullptr) {
        hts_setpause(global_opt, paused ? 1 : 0);
    }
}), loginHost(new BrowserLoginHost(this))
{
    setupUi(this);
    setAcceptDrops(true); // Qt 6.4's QMainWindow refuses drops by default
    installFocusRing();

    mainWidget = this;

    currentAppDir = qApp->applicationDirPath();

    currentLang = "English";


    mth = nullptr;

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

    widgets[StartPage] = new StartTab(this);
    gridLayoutM->addWidget(widgets[StartPage]);

    widgets[NewProjPage] = new NewProjTab(this);
    gridLayoutM->addWidget(widgets[NewProjPage]);

    widgets[OptionsPage] = new OptionsTab(this);
    gridLayoutM->addWidget(widgets[OptionsPage]);

    widgets[ConfirmPage] = new ConfirmTab(this);
    gridLayoutM->addWidget(widgets[ConfirmPage]);

    widgets[ProgressPage] = new ProgressTab(this);
    gridLayoutM->addWidget(widgets[ProgressPage]);

    widgets[FinalPage] = new FinalTab(this);
    gridLayoutM->addWidget(widgets[FinalPage]);

    // The cap keeps the splitter from giving the buttons spare room, but must not cut a large font.
    groupButtons->setMaximumHeight(qMax(groupButtons->maximumHeight(), groupButtons->sizeHint().height()));
    pagesScroll = wrapInScrollArea(groupMain);
    // As in WinHTTrack, Tab goes from the page to the wizard buttons.
    setTabOrder(buttonsWidget->helpButton, dirView);
    // Width the window gains or frees goes to the page, so the project tree keeps its width.
    splitter_2->setStretchFactor(0, 0);
    splitter_2->setStretchFactor(1, 1);

    timerProgressUpdate = new QTimer(this);
    timerDirRefresh =  new QTimer(this);

    connect(timerProgressUpdate, &QTimer::timeout, progressTab(), &ProgressTab::update);
    connect(timerDirRefresh, &QTimer::timeout, this, &HTTraQt::refreshDirModel);

    // A log-off or shutdown stops the mirror, so that the engine marks it as interrupted.
    connect(qApp, &QGuiApplication::commitDataRequest, this, &HTTraQt::sessionEnding);

    termine = false;
    soft_term_requested = false;

    dModel.setReadOnly(true);

    dirView->setModel(&dModel);

    setCentralWidget(centralwidget);

    dirView->setColumnHidden(1, true);
    dirView->setColumnHidden(2, true);
    dirView->setColumnHidden(3, true);
    dirView->setAnimated(false);
    dirView->setIndentation(20);
    dirView->header()->setTextElideMode(Qt::ElideMiddle); // the header is the base path, whose end names the folder
    dirView->setSortingEnabled(true);
    connect(dirView, &QTreeView::activated, this, &HTTraQt::openTreeItem);
    dirView->installEventFilter(this);
    dirViewFocus = dirView->focusPolicy();
    connect(&dModel, &QAbstractItemModel::rowsInserted, this, &HTTraQt::updateDirViewFocus);
    connect(&dModel, &QAbstractItemModel::rowsRemoved, this, &HTTraQt::updateDirViewFocus);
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

    // Grey a menu title while none of its items can be used.
    for (QMenu *menu : {menuMirror, menuLog, menuWindow}) {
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
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_LANGFILE_FAILED), QMessageBox::Critical);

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
    snapshotWizardInput();
}


void HTTraQt::clearStatsBuffer()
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


void HTTraQt::threadFinished()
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
    {
        QMutexLocker lock(&mutex);
        pollEngine();
    }

    if (global_opt != nullptr) {
        hts_free_opt(global_opt);
        global_opt = nullptr;
    }

    // As in WinHTTrack, the title says how the mirror ended.
    showEndTitle(end);

    // The final page keeps the log in view once the mirror is over.
    ProgressTab *progress = progressTab();
    progress->showLog();
    progress->moveLogPages(progress->tabWidget, finalTab()->logTabs);

    finalTab()->showEndState(end, message, reason);

    // A window hidden in the tray comes back without the focus, and a minimized one stays, as in WinHTTrack.
    if (isHidden() && trayIcon != nullptr && staysInTrayAtMirrorEnd(windowState())) {
        trayIcon->showMessage(PROGRAM_NAME, translate(mirrorEndTitleId(end)));
    } else if (isHidden()) {
        showFromTrayQuietly();
    }

    notifyMirrorEnd();
    buttonsWidget->onNext(); // to log page
    // Focus lands on Finish, so screen readers are also told the outcome.
    announce(finalTab()->label1176, translate(mirrorEndTitleId(end)) + "\n" + finalTab()->label1176->text());
    onEndMirror();

    timerProgressUpdate->stop();
    timerDirRefresh->stop();

    /* Aborted mirror or finished? */
    // The lock makes the next run preselect "Continue interrupted download", so losing it is only a warning.
    if (!markInterrupted(currentProjectDir(), mirrorEndResumable(end))) {
        qWarning() << "cannot write the interrupted.lock of" << currentProjectDir();
    }

    if (mth != nullptr) {
        mth->wait(); // finished() is sent before the thread is done with its own data
    }

    delete mth;
    mth = nullptr;
    statusBar()->clearMessage(); // back to "Ready"

    if (quitConfirmed) {
        qApp->quit();
    }
}



void HTTraQt::showTree(bool on)
{
    QList<int> sizes = splitter_2->sizes();
    const int total = sizes.value(0) + sizes.value(1);

    if (on) {
        const int width = treeWidth > 0 ? treeWidth : dirView->sizeHint().width();
        splitter_2->setSizes({width, qMax(0, total - width)});
        updateDirViewFocus();
        return;
    }

    treeWidth = sizes.value(0);

    if (dirView->hasFocus()) {
        switchPane(); // the focus must not stay in a closed pane
    }

    splitter_2->setSizes({0, total});
    updateDirViewFocus();
}


void HTTraQt::switchPane()
{
    QWidget *focused = focusWidget();

    if (focused != dirView && (dirView->focusPolicy() & Qt::TabFocus)) {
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
        makeBaseFolder(currentWorkDir);
        newProj = true;
    }

    dirView->reset();
    statusBar()->clearMessage();
    setDirViewRoot(currentWorkDir);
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
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_NO_CACHE_CONTINUE), QMessageBox::Critical);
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
    projectDir = currentProjectDir() + "/";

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
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_MIRROR_ERR), QMessageBox::Warning);

        return; // nothing was found
    }
}

void HTTraQt::createActions()
{
    QAction *stepHelpAct = new QAction(this);
    stepHelpAct->setObjectName("stepHelpAct");
#ifdef Q_OS_MACOS
    // QKeySequence::HelpContents has no key on the offscreen platform.
    stepHelpAct->setShortcuts({QKeySequence(Qt::Key_F1), QKeySequence(Qt::CTRL | Qt::Key_Question)});
#else
    stepHelpAct->setShortcut(QKeySequence(Qt::Key_F1)); // as in WinHTTrack
#endif
    connect(stepHelpAct, &QAction::triggered, buttonsWidget, &buttonPanel::onHelp);
    addAction(stepHelpAct);

    // Set the keys here, because a catalog may omit "\tCtrl+N".
    newProjAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    openProjAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_O));
    connect(newProjAct, &QAction::triggered, this, &HTTraQt::newProject);

    connect(openProjAct, &QAction::triggered, this, &HTTraQt::openProject);

    connect(delProjAct, &QAction::triggered, this, &HTTraQt::deleteProject);


    browseAct->setShortcut ( tr ( "Ctrl+B" ) );
    connect(browseAct, &QAction::triggered, this, &HTTraQt::browseSites);

    loadDefOptAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L)); // WinHTTrack's accelerators
    connect(loadDefOptAct, &QAction::triggered, this, &HTTraQt::loadDefaultOptions);

    // As in WinHTTrack, F6 and Shift+F6 both go to the other pane, because there are two.
    QAction *paneAct = new QAction(this);
    paneAct->setShortcuts({QKeySequence(Qt::Key_F6), QKeySequence(Qt::SHIFT | Qt::Key_F6)});
    addAction(paneAct);
    connect(paneAct, &QAction::triggered, this, &HTTraQt::switchPane);

    connect(saveOptAct, &QAction::triggered, this, &HTTraQt::saveDefaultOptions);

    connect(resetOptToDefAct, &QAction::triggered, this, &HTTraQt::resetToDefault);

    connect(endNoticeAct, &QAction::toggled, this, [](bool on) {
        userSettings().setValue("EndNotice", on);
    });

    connect(loadOptAct, &QAction::triggered, this, &HTTraQt::loadOptionsFromFile);

    recentMenu = new QMenu(this);
    menuFile->insertMenu(exitAct, recentMenu);
    menuFile->insertSeparator(exitAct);
    connect(recentMenu, &QMenu::triggered, this, &HTTraQt::openRecent);
    rebuildRecentMenu();

#ifndef Q_OS_WIN
    exitAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q)); // QKeySequence::Quit is empty under some platform themes
#endif
    connect(exitAct, &QAction::triggered, this, &HTTraQt::quit);

    connect(saveOptAsAct, &QAction::triggered, this, &HTTraQt::saveOptionsAs);

#ifndef Q_OS_MACOS
    modifyOptAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M)); // Cmd+M is Minimize on macOS
#endif
    connect(modifyOptAct, &QAction::triggered, this, &HTTraQt::modifyOptions);

    pauseOptAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_P));
    connect(pauseOptAct, &QAction::triggered, this, &HTTraQt::pauseTransfer);

    connect(viewLogAct, &QAction::triggered, this, &HTTraQt::viewLog);

    connect(viewErrLogAct, &QAction::triggered, this, &HTTraQt::viewErrorLog);

    connect(viewTransferAct, &QAction::triggered, this, &HTTraQt::viewTransfers);

    connect(hideAct, &QAction::triggered, this, &HTTraQt::hideWindow);

    minimizeAct = new QAction(this);
    connect(minimizeAct, &QAction::triggered, this, &QWidget::showMinimized);
    zoomAct = new QAction(this);
    connect(zoomAct, &QAction::triggered, this, [this] { isMaximized() ? showNormal() : showMaximized(); });
#ifdef Q_OS_MACOS
    minimizeAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_M));
    menuWindow->insertActions(hideAct, {minimizeAct, zoomAct});
    menuWindow->insertSeparator(hideAct);
#endif

    treeAct = new QAction(this);
    treeAct->setCheckable(true);
    menuWindow->insertAction(hideAct, treeAct); // after the macOS Minimize and Zoom, which come first there
    menuWindow->insertSeparator(hideAct);
    connect(menuWindow, &QMenu::aboutToShow, this, [this] { treeAct->setChecked(splitter_2->sizes().value(0) > 0); });
    connect(treeAct, &QAction::triggered, this, &HTTraQt::showTree);
    connect(splitter_2, &QSplitter::splitterMoved, this, &HTTraQt::updateDirViewFocus);

    restAct = new QAction(translate(_OPEN), this);
    connect(restAct, &QAction::triggered, this, &HTTraQt::restoreWindow);

    trayExitAct = new QAction(translate(quitCommandId), this);
    trayExitAct->setObjectName("trayExitAct");
    connect(trayExitAct, &QAction::triggered, this, &HTTraQt::trayExit);
    trayAboutAct = new QAction(translate(_ABOUTPROG), this); // its own action, so the tray copy never takes the macOS About role
    trayAboutAct->setObjectName("trayAboutAct");
    connect(trayAboutAct, &QAction::triggered, this, &HTTraQt::about);

    connect(checkAct, &QAction::triggered, this, &HTTraQt::checkUpdates);

    connect(contentAct, &QAction::triggered, this, &HTTraQt::contens);

    connect(stepByStepAct, &QAction::triggered, this, &HTTraQt::stepByStep);

    connect(aboutAct, &QAction::triggered, this, &HTTraQt::about);

    connect(aboutQtAct, &QAction::triggered, this, &HTTraQt::aboutQt);

    setMenuRoles();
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

    trayIconMenu->addAction(trayAboutAct); // WinHTTrack's order
    trayIconMenu->addAction(pauseOptAct);
    trayIconMenu->addAction(trayExitAct);
    clearMenuRoles(trayIconMenu->actions());

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        hideAct->setEnabled(false);
        return;
    }

    QApplication::setQuitOnLastWindowClosed(false);
    trayIcon = new QSystemTrayIcon(this);

    connect(trayIcon, &QSystemTrayIcon::activated, this, &HTTraQt::iconActivated);
    connect(trayIcon, &QSystemTrayIcon::messageClicked, this, &HTTraQt::restoreWindow);

    trayIcon->setContextMenu(trayIconMenu);

    trayIcon->setIcon(windowIcon());
}


void HTTraQt::iconActivated(QSystemTrayIcon::ActivationReason reason)
{
    switch (reason) {
        case QSystemTrayIcon::Trigger:
#ifndef Q_OS_MACOS // a click on a macOS menu bar icon opens its menu
            restoreWindow();
#endif
            break;

        case QSystemTrayIcon::DoubleClick:
            restoreWindow();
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


bool HTTraQt::staysInTrayAtMirrorEnd(Qt::WindowStates state)
{
#ifdef Q_OS_WIN // Windows shows a window without the focus only at its normal size
    return (state & (Qt::WindowMaximized | Qt::WindowMinimized)) != 0;
#else
    Q_UNUSED(state);
    return false;
#endif
}


void HTTraQt::showFromTrayQuietly()
{
    if (trayIcon != nullptr) {
        trayIcon->hide();
    }

    // Qt::WA_ShowWithoutActivating applies only when the window is created, so set the property the platforms read at show.
    QWindow *win = windowHandle();

    if (win != nullptr) {
        win->setProperty("_q_showWithoutActivating", true);
    }

    show();

    if (win != nullptr) {
        win->setProperty("_q_showWithoutActivating", false);
    }
    attentionAlert(this, 0);
}


void HTTraQt::sessionEnding()
{
    writeGUISettings(); // the session may end the program without a close event

    if (mirrorStoppable(global_opt, termine, soft_term_requested)) {
        onStopAll();
    }
}


void HTTraQt::trayExit()
{
    if (trayIcon != nullptr && trayIcon->isVisible()) {
        restoreWindow();
    }

    // In the wizard there is nothing to stop, so Exit quits.
    if (inWizard()) {
        onQuit();
        return;
    }

    buttonsWidget->onStop();
}


bool HTTraQt::startWindow(const QStringList &args)
{
    return QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
}


void HTTraQt::pauseTransfer()
{
    pauseHeld = pauseOptAct->isChecked();
    reloginQueue.setUserPause(pauseOptAct->isChecked());
}


void HTTraQt::onStopAll()
{
    // Request the stop first, because the calls below can resume the engine.
    requestStop(global_opt, soft_term_requested, termine_requested);
    pauseOptAct->setChecked(false);
    pauseHeld = false; // Stop also ends an engine pause
    abortRelogin();

    // The engine waits for an open question, so answer it.
    for (LinkDialog *d : findChildren<LinkDialog *>()) {
        d->reject();
    }
}


void HTTraQt::addDroppedUrls(const QStringList &urls)
{
    if (MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_ADDURLQ) + urls.join("\n"),
                         QMessageBox::Question, QMessageBox::Yes, translate(_ADD_VERB)) != QMessageBox::Yes) {
        return;
    }

    auto liveOpt = [this]() {
        return mirrorStoppable(global_opt, termine, soft_term_requested) ? global_opt : nullptr;
    };
    auto resume = [this]() {
        reloginQueue.setUserPause(false);
        pauseHeld = false;
    };
    auto done = [this](AddUrlsResult res) {
        pauseTransfer();

        if (res != AddUrlsResult::Added) {
            MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_ADDURL_REFUSED), QMessageBox::Warning);
        }
    };
    addUrlsToMirror(this, liveOpt, urls, resume, done);
}


void HTTraQt::viewTransfers()
{
    // As in WinHTTrack, this shows the first transfer row, and nothing when it is empty.
    progressTab()->showTransfer(0, 0);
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
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_NOBROWSER).arg(url.isLocalFile() ? QDir::toNativeSeparators(url.toLocalFile()) : url.toDisplayString()), QMessageBox::Warning);
    }
}


void HTTraQt::openHelp(const QUrl &url, QWidget *parent)
{
    if (!urlOpener(url)) {
        MessageBox::exec(parent ? parent : this, QStringLiteral(PROGRAM_NAME), translate(_NOHELP), QMessageBox::Warning);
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
    connect(bar, &QStatusBar::messageChanged, bar, [this, bar](const QString &text) {
        if (text.isEmpty()) {
            bar->showMessage(idleStatus());
        }
    });
    bar->showMessage(idleStatus());
}


QString HTTraQt::idleStatus() const
{
    if (mth != nullptr) {
        return translate(_INPROGRESS) + " " + currentProject;
    }

    return translate(_READY);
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
        case 0: // start tab
            enterStartPage();
            break;

        case 1: // new project tab or select project
            enterProjectPage();
            break;

        case 2: // options tab
            if (!enterOptionsPage()) {
                return;
            }

            break;

        case 3: // confirm tab with delay time
            if (!enterConfirmPage()) {
                return;
            }

            break;

        case 4: // progress tab
            if (!enterProgressPage()) {
                return;
            }

            break;

        case 5: // log tab
            break;

        default:
            return;
    }

    currentTab = pageNum;

    const bool running = pageNum == 4;
    viewLogAct->setEnabled(running);
    viewErrLogAct->setEnabled(running);
    pauseOptAct->setEnabled(running);
    viewTransferAct->setEnabled(running);
    modifyOptAct->setEnabled(running);

    // Unlike WinHTTrack, keep the end notice usable, because the mirror reads it when it ends.
    for (QAction *act : menuPreferences->actions()) {
        act->setEnabled(pageNum < 4 || act == endNoticeAct);
    }

    macPrefsAct->setEnabled(pageNum < 4); // in no menu outside macOS

    if (running) {
        launch();
    }

    // The buttons are enabled first, because a disabled Next cannot take the focus.
    buttonsWidget->onButtons(pageNum);
    wizardMnemonics(); // the buttons' texts depend on the page

    if (pageNum == 1) {
        newProjTab()->updateNext();
    }

    widgets[pageNum]->show();
    // Focus the new page before the old one hides, or the focus passes through the tree and selects a folder.
    focusPage(pageNum);

    for (int i = 0; i <= 5; i++) {
        if (i != pageNum && !widgets[i]->isHidden()) {
            widgets[i]->hide();
        }
    }

    fitScrollArea(pagesScroll);
}


void HTTraQt::focusPage(int pageNum)
{
    QWidget *target = nullptr;

    switch (pageNum) {
        case NewProjPage:
            target = newProjTab()->comboProjName;
            // Typing replaces a name already there, as in WinHTTrack.
            newProjTab()->comboProjName->lineEdit()->selectAll();
            break;

        case OptionsPage:
            target = optionsTab()->textEdit;
            break;

        case ConfirmPage:
            target = confirmTab()->radioStart->isChecked() ? confirmTab()->radioStart : confirmTab()->radioSave;
            break;

        case ProgressPage:
            // The focus leaves the disabled Next, so a second Enter cannot reach Stop.
            target = progressTab()->tabWidget;
            break;

        case StartPage:
        case FinalPage:
            // As in WinHTTrack, Space and Enter press Next here.
            target = buttonsWidget->nextButton;
            break;

        default:
            return;
    }

    target->setFocus(Qt::OtherFocusReason);
}


void HTTraQt::enterStartPage()
{
    // WinHTTrack keeps the name the project page was left with, so New and Open then use a new window.
    if (currentTab == 1) {
        NewProjTab *tab = newProjTab();
        const QString base = tab->editBasePath->text();
        const QString name = usableProjectName(base, tab->comboProjName->currentText());
        typedProjectDir = name.isEmpty() ? QString() : base + "/" + name;
    }
}


void HTTraQt::enterProjectPage()
{
    newProjTab()->editBasePath->setText(currentWorkDir);
    // An unchanged path sends no textChanged, so list the projects made since the page was last shown.
    newProjTab()->rebuildDirList();

    if (!wizardRestarted) { // a new wizard starts with no name, as in WinHTTrack
        newProjTab()->selectProj(currentProject);
    }
}


bool HTTraQt::enterOptionsPage()
{
    if (currentTab == 1) {   // prüfe, ob die parameter i.o. sind: aus NewProjTab
        if (newProjTab()->testIt() == false) {   // projektname muss vorhanden sein
            return false;
        }
    }

    bool nProj = rebuildWorkDirView();

    if (currentTab == 1) {
        // A child of the project folder, so that the tree opens the project folder.
        dirView->scrollTo(dModel.index(currentProjectDir() + "/hts-cache"));
    }

    QString url;
    GetProfile("CurrentUrl", url);
    optionsTab()->textEdit->setPlainText(url);

    QString urlFile;
    GetProfile("CurrentURLList", urlFile);
    optionsTab()->label1286->setText(urlFile);

    QComboBox *actionBox = optionsTab()->comboAction;

    // Open on the project's saved action, as WinHTTrack does.
    if (actionProject != currentProjectDir()) {
        actionProject = currentProjectDir();
        int savedAction = 0;
        GetProfile("CurrentAction", savedAction);
        actionBox->setCurrentIndex(savedAction >= 0 && savedAction < actionBox->count() ? savedAction : 0);
    }

    if (nProj == false) {
        optionsTab()->updateLastAction();
        getOptions();
    } else {
        // With no cache, only a continue action falls back to Download, as in WinHTTrack.
        if (isContinueAction(actionBox->currentIndex())) {
            actionBox->setCurrentIndex(0);
        }

        getOptions(); // a project not mirrored yet keeps its saved options
    }

    projectChosen = true;
    showProjectTitle();

    // Back then Next keeps the snapshot, so changes made before Back still count.
    if (wizardSnapshotDue) {
        snapshotWizardInput();
        wizardSnapshotDue = false;
    }

    return true;
}


bool HTTraQt::enterConfirmPage()
{
    if (currentTab == 2) {
        if (optionsTab()->testIt() == false) {
            return false;
        }

        const int action = optionsTab()->comboAction->currentIndex();

        if (isContinueAction(action) && !checkContinue(true)) {
            return false;
        }
    }

    QString url = optionsTab()->textEdit->toPlainText();
    SetProfile("CurrentUrl", url);

    QString urlFile = optionsTab()->urlListFile();
    SetProfile("CurrentURLList", urlFile);


    getMainOptionsFromGUI();

    return true;
}


bool HTTraQt::enterProgressPage()
{
    if (!launchChecksPass()) {
        return false;
    }

    // The one save before a launch: nothing is copied into the project, and no engine runs, without it.
    if (!writeSettings(false)) {
        return false;
    }

    rememberProject();

    if (!engineKeepsPath(currentProjectDir())) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), "The engine cannot use this project folder, because its path is relative, "
                         "holds a comma, a quote, a backslash or a control character, or ends with #. Rename the folder, then start again.",
                         QMessageBox::Critical);
        return false;
    }

    if (!resetOptionsLog(currentProjectDir())) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(currentProjectDir() + "/hts-cache/doit.log")), QMessageBox::Warning);
        return false;
    }

    return true;
}


bool HTTraQt::launchChecksPass()
{
    // Refuse before leaving the confirm page.
    if (cmdArgumentsOptions(optionsTab()->comboAction->currentIndex()).isEmpty()) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_SETTINGS_TOO_LONG), QMessageBox::Critical);
        return false;
    }

    // an address word the engine refuses aborts the mirror, so name it while the box can be edited
    QString url;
    GetProfile("CurrentUrl", url);
    const QString word = refusedLaunchWord(url, translate(_LAUNCH_WORD_CUT));

    if (!word.isEmpty()) {
        MessageBox::execWords(this, QStringLiteral(PROGRAM_NAME), translate(_LAUNCH_URL_REFUSED), launchWordList({word}, translate(_AND_MORE)));
        return false;
    }

    // the box may come from a project made elsewhere
    const QStringList dangerous = dangerousLaunchWords(url, translate(_LAUNCH_WORD_CUT));

    if (!dangerous.isEmpty()) {
        MessageBox::execWords(this, QStringLiteral(PROGRAM_NAME), translate(_LAUNCH_URL_DANGEROUS), launchWordList(dangerous, translate(_AND_MORE)));
        return false;
    }

    QString rules;
    GetProfile("WildCardFilters", rules);
    const QStringList dangerousRules = dangerousLaunchWords(rules, translate(_LAUNCH_WORD_CUT));

    if (!dangerousRules.isEmpty()) {
        MessageBox::execWords(this, QStringLiteral(PROGRAM_NAME), translate(_LAUNCH_RULES_DANGEROUS), launchWordList(dangerousRules, translate(_AND_MORE)));
        return false;
    }

    const QStringList dropped = droppedProfileWords();

    if (!dropped.isEmpty()
            && !MessageBox::askWords(this, QStringLiteral(PROGRAM_NAME), translate(_PROFILE_DROPPED),
                                     launchWordList(dropped, QString(), dropped.size()), translate(_START_ANYWAY))) {
        return false;
    }

    if (userStructureDropped()) { // as WinHTTrack, warn, then mirror with the default naming
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_USERDEF_DROPPED), QMessageBox::Warning);
    }

    if (!startEngineNetwork()) {
        MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), translate(_WINSOCK_FAILED), QMessageBox::Critical);
        return false;
    }

    return true;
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
    const QString dir = currentProjectDir();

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
        addHelpKey(dialog, guideUrl(helpDirs, wizardHelpTopic(FinalPage)));
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
        logWindow = dialog;
        logWindowDir = dir;
        return;
    }

    QString l = translate(_NOLOGFILES);
    l.replace("%s", currentProject);
    MessageBox::exec(this, QStringLiteral(PROGRAM_NAME), l, QMessageBox::Warning);
}

void HTTraQt::quit()
{
    if (!quitConfirmed) {
        const bool mirrorRuns = mth != nullptr || currentTab == 4;

        // A second Exit can confirm while this box is open, and must not press Stop twice.
        if (mirrorRuns && (MessageBox::exec(this, translate(_QUIT), translate(_REALLYQUIT), QMessageBox::Question, QMessageBox::Yes,
                                            translate(_QUIT_VERB)) == QMessageBox::No
                           || quitConfirmed)) {
            return;
        }

        // With no mirror, ask only when changed wizard input would be lost.
        if (!mirrorRuns && !discardWizardInput()) {
            return;
        }

        writeGUISettings();
        quitConfirmed = true;
    }

    // The engine must end the mirror itself, so that the next run can continue it.
    if (mth != nullptr) {
        onStopAll();
        return;
    }

    qApp->quit();
}


void HTTraQt::closeEvent(QCloseEvent* ce)
{
    // Qt 6 sends this event again from qApp->quit().
    if (quitConfirmed && mth == nullptr) {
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


void HTTraQt::linkBanner(QToolButton *banner)
{
    banner->setIcon(QIcon(mainpix));
    banner->setIconSize(mainpix.deviceIndependentSize().toSize());
    banner->setFixedSize(banner->iconSize() + QSize(12, 12)); // the focus frame needs room around the logo
    banner->setAutoRaise(true);
    banner->setCursor(Qt::PointingHandCursor);
    banner->setAccessibleName(QStringLiteral("HTTrack Website Copier: Open Source offline browser")); // the logo's text
    banner->setToolTip(QStringLiteral(HTTRACK_STR));
    connect(banner, &QToolButton::clicked, this, [this] {
        openInBrowser(QUrl(HTTRACK_STR));
    });
}


bool HTTraQt::isPlainEnter(const QKeyEvent *event)
{
    const bool enter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    return enter && !(event->modifiers() & ~Qt::KeypadModifier) && !event->isAutoRepeat();
}


void HTTraQt::keyPressEvent(QKeyEvent *event)
{
    QWidget *focused = focusWidget();

    const bool enterInTree = focused == dirView && isPlainEnter(event);

    // Enter opens a tree item or clicks a focused push or tool button. On a check box, it means Next.
    if (enterInTree || !isPlainEnter(event)) {
#ifdef Q_OS_MACOS
        if (enterInTree && dirView->currentIndex().isValid()) {
            openTreeItem(dirView->currentIndex()); // macOS views do not emit activated on Enter
        }
#endif
        QMainWindow::keyPressEvent(event);
    } else if (qobject_cast<QPushButton *>(focused) != nullptr || qobject_cast<QToolButton *>(focused) != nullptr) {
        static_cast<QAbstractButton *>(focused)->click();
    } else {
        buttonsWidget->nextButton->click();
    }
}


void HTTraQt::setDirViewRoot(const QString &dir)
{
    dirView->setRootIndex(dModel.index(dir));
    updateDirViewFocus();
}


void HTTraQt::updateDirViewFocus()
{
    // The page cannot be closed, so a laid-out splitter gives it a width.
    if (splitter_2->sizes().value(0) == 0 && splitter_2->sizes().value(1) > 0) {
        dirView->setFocusPolicy(Qt::NoFocus); // Tab and F6 skip a closed tree
        return;
    }

    dirView->setFocusPolicy(dModel.rowCount(dirView->rootIndex()) > 0 ? dirViewFocus : Qt::ClickFocus);
}


bool HTTraQt::eventFilter(QObject *watched, QEvent *event)
{
    // Holding Enter opens the item only once.
    if (watched == dirView && event->type() == QEvent::KeyPress) {
        const QKeyEvent *key = static_cast<QKeyEvent *>(event);

        if (key->isAutoRepeat() && (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)) {
            return true;
        }
    }

    return QMainWindow::eventFilter(watched, event);
}


void HTTraQt::about()
{
    AboutDialog ad(this);
    addHelpKey(&ad, helpUrl(helpDirs, helpContentsPage));
    ad.exec();
}
