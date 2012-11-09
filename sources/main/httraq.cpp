/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012 by Eduard Kalinowski                                 *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; you can redistribute it and/or                *
 * modify it under the terms of the GNU Lesser General Public              *
 * License as published by the Free Software Foundation; either            *
 * version 3 of the License, or (at your option) any later version.        *
 *                                                                         *
 * HTTraQt is distributed in the hope that it will be useful, but          *
 * WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.                    *
 *                                                                         *
 * See the GNU Lesser General Public License for more details.             *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <QtGui>
#include <QMenu>
#include <QDir>
#include <QIcon>
#include <QTreeView>
#include <QSound>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <exception>
#include <assert.h>

#include "./includes/htinterface.h"
#include "./includes/httraq.h"
#include "./includes/buttonPanel.h"
#include "./includes/AboutDialog.h"
#include "../options/includes/OptionsDialog.h"
// #include "ProcessTab.h"


class OptionsDialog;

class ProcessTab;


HTTraQt* mainWidget;

using namespace std;


class MyThread : public QThread
{
    public:
        void run();
};

void MyThread::run()
{
    httraq_main();
}

void HTTraQt::launch()
{
    cmdArgumentsOptions();

    MyThread* mth;
    mth = new MyThread;
    mth->start();
}


HTTraQt::HTTraQt(QWidget* parent, Qt::WindowFlags flags)
    : QMainWindow(parent, flags)
{
    setupUi(this);

    mainWidget = this;

    currentAppDir = QDir::currentPath();

    currentLang = "English";

    if (readLangDir() == false) { // init from langFiles variable in format "filename:language"
        QMessageBox::critical(this, "Error", "Directory with other languages not found\nDefault GUI language is english");
//         exit(-1);
    }

    currentTab = 0;
    maxConnections = 32;

    buttonsWidget = new buttonPanel(groupButtons);

    widgets[0] = new StartTab(groupMain);
    widgets[1] = new NewProjTab(groupMain);
    widgets[2] = new OptionsTab(groupMain);
    widgets[3] = new ConfirmTab(groupMain);
    widgets[4] = new ProcessTab(groupMain);
    widgets[5] = new FinalTab(groupMain);

    // flag de termination
    termine = 0;
    process = NULL;
    termine_requested = 0;
    shell_terminated = 0;
    soft_term_requested = 0;

    setWindowIcon(QIcon(main_xpm));

    treeView->setModel(&model);

    setCentralWidget(centralwidget);

    treeView->setColumnHidden(1, true);
    treeView->setColumnHidden(2, true);
    treeView->setColumnHidden(3, true);
    treeView->setAnimated(false);
    treeView->setIndentation(20);
    treeView->setSortingEnabled(true);

    connect(treeView, SIGNAL(expanded(const QModelIndex &)), this, SLOT(treeItemClicked(const QModelIndex &)));
    connect(treeView, SIGNAL(collapsed(const QModelIndex &)), this, SLOT(treeItemClicked(const QModelIndex &)));

    resetDefaultOptions();

    readGUISettings();

    readSettings(true); // global settings

    statusBar()->showMessage("Current directory: " + currentWorkDir);

    createActions();
    createToolBars();
    createStatusBar();


    if (getLangTable() == false) {
        QMessageBox::critical(this, "Error", "Can't open language file!\nDefault GUI language is english");
        currentLang = "English";
    }

    for (QVector<QAction*>::iterator itL = actLangSelect.begin(); itL != actLangSelect.end(); ++itL) {
        if ((*itL)->text() == currentLang) {
            (*itL)->setChecked(true);
            break;
        }
    }

    setLangGUI();

    activatePage(0);
}

bool HTTraQt::treeItemClicked(const QModelIndex &m)
{
    treeView->resizeColumnToContents(0);
}


bool HTTraQt::rebuildWorkDirView()
{
    if (currentWorkDir.length() == 0)
        currentWorkDir = QDir::homePath() + "/My Web Sites";

//     currentWorkDir = QDir::homePath() + "/My Web Sites";

    QDir wDir(currentWorkDir);
    if (wDir.exists() == false) {
        wDir.mkpath(currentWorkDir);
    }

    treeView->reset();
    treeView->setRootIndex(model.index(currentWorkDir));
    model.refresh();
}


bool HTTraQt::checkContinue(QString projectDir)
{
    QString st1, st2;

    if (projectDir.length() <= 0) {
        return false;
    }

    if ((QFile::exists(projectDir + "/hts-cache/new.zip") || QFile::exists(projectDir + "/hts-cache/new.dat")) && (QFile::exists(projectDir + "/hts-cache/new.ndx"))) {
        return true;
    }

    if ((QFile::exists(projectDir + "/hts-cache/old.zip") || QFile::exists(projectDir + "/hts-cache/old.dat")) && (QFile::exists(projectDir + "/hts-cache/old.ndx"))) {
        return true;
    }

    st1 = translateString("Error");

    st2 = translateString("* * MIRROR ERROR! * *\nHTTraQt has detected that the current mirror is empty. If it was an update, the previous mirror has been restored.\nReason: the first page(s) either could not be found, or a connection problem occured.\n=&gt; Ensure that the website still exists, and/or check your proxy settings! &lt;=");

    QMessageBox::warning(this, st1, st2);

    return false;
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
    qDebug() << "displayProgressMsg:" << result ;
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

    qDebug() << "displayOutputMsg:" << line ;
}

// // reprise possible?
// int HTTraQt::check_continue(char* pathlog)
// {
//     char catbuff[CATBUFF_SIZE];
//     char catbuff2[CATBUFF_SIZE];
//     char catbuff3[CATBUFF_SIZE];
//     string path_log;
//
//     path_log = pathlog;
// //     strcpybuff(path_log,pathlog);
//     if (strlen(path_log)>0)
//         if ((path_log[strlen(path_log)-1]!='/') && (path_log[strlen(path_log)-1]!='\\'))
//             strcatbuff(path_log,"/");
//     if (
//         fexist(fconcat(catbuff,path_log,"hts-cache/new.zip"))
//         ||
//         (fexist(fconcat(catbuff2,path_log,"hts-cache/new.dat"))) && (fexist(fconcat(catbuff3,path_log,"hts-cache/new.ndx")))
//     ) {  // il existe déja un cache précédent.. renommer
//         //if (fexist(fconcat(path_log,"hts-cache/doit.log"))) {    // un cache est présent
//         return 1;
//         //}
//     }
//     if (
//         fexist(fconcat(catbuff,path_log,"hts-cache/old.zip"))
//         ||
//         (fexist(fconcat(catbuff2,path_log,"hts-cache/old.dat"))) && (fexist(fconcat(catbuff3,path_log,"hts-cache/old.ndx")))
//     ) {  // il existe déja un ancien cache précédent.. renommer
//         return 1;
//     }
//     AfxMessageBox(LANG(LANG_F2 /*"There is no cache in the directory indicated\nWinHTTrack can not find any interrupted mirror!"*/),MB_OK+MB_ICONSTOP);
//     return 0;
// }

void HTTraQt::processFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
}

void HTTraQt::createActions()
{
//     newProjAct->setShortcut ( tr ( "Ctrl+N" ) );
    newProjAct->setStatusTip(tr("Create a new project"));
    connect(newProjAct, SIGNAL(triggered()), this, SLOT(newProject()));

//     openProjAct->setShortcut ( tr ( "Ctrl+O" ) );
    openProjAct->setStatusTip(tr("Open project"));
    connect(openProjAct, SIGNAL(triggered()), this, SLOT(openProject()));

//     saveProjAct->setShortcut ( tr ( "Ctrl+S" ) );
    saveProjAct->setStatusTip(tr("Save project"));
    connect(saveProjAct, SIGNAL(triggered()), this, SLOT(saveProject()));

//     delProjAct->setShortcut ( tr ( "Ctrl+D" ) );
    delProjAct->setStatusTip(tr("Delete a project"));
    connect(delProjAct, SIGNAL(triggered()), this, SLOT(deleteProject()));

//     browsProjAct->setShortcut ( tr ( "Ctrl+B" ) );
    browsProjAct->setStatusTip(tr("Browse exists projects"));
    connect(browsProjAct, SIGNAL(triggered()), this, SLOT(browseSites()));

//     loadDefOptAct->setShortcut ( tr ( "Ctrl+L" ) );
    loadDefOptAct->setStatusTip(tr("Load default options"));
    connect(loadDefOptAct, SIGNAL(triggered()), this, SLOT(loadDefaultOptions()));

    saveOptAct->setStatusTip(tr("Save default options"));
    connect(saveOptAct, SIGNAL(triggered()), this, SLOT(saveDefaultOptions()));

//     resetOptToDefAct->setShortcut ( tr ( "Ctrl+R" ) );
    resetOptToDefAct->setStatusTip(tr("Reset to default options"));
    connect(resetOptToDefAct, SIGNAL(triggered()), this, SLOT(resetToDefault()));

    loadOptAct->setStatusTip(tr("Load options..."));
    connect(loadOptAct, SIGNAL(triggered()), this, SLOT(loadOptions()));

//     recentAct->setShortcut ( tr ( "Ctrl+R" ) );
    recentAct->setStatusTip(tr("Recent file"));
    connect(recentAct, SIGNAL(triggered()), this, SLOT(recent()));

//     exitAct->setShortcut ( tr ( "Ctrl+X" ) );
    exitAct->setStatusTip(tr("Exit"));
    connect(exitAct, SIGNAL(triggered()), this, SLOT(quit()));

    saveOptAsAct->setStatusTip(tr("Save options as..."));
    connect(saveOptAsAct, SIGNAL(triggered()), this, SLOT(saveOptionsAs()));

    langPrefAct->setStatusTip(tr("Language preference..."));
//     connect(langPrefAct, SIGNAL(triggered()), this, SLOT(langPreference()));

//     modifyOptAct->setShortcut ( tr ( "Ctrl+M" ) );
    modifyOptAct->setStatusTip(tr("Modify options"));
    connect(modifyOptAct, SIGNAL(triggered()), this, SLOT(modifyOptions()));

//     pauseOptAct->setShortcut ( tr ( "Ctrl+P" ) );
    pauseOptAct->setStatusTip(tr("Pause transfer"));
    connect(pauseOptAct, SIGNAL(triggered()), this, SLOT(pauseTransfer()));

    viewLogAct->setStatusTip(tr("View log"));
    connect(viewLogAct, SIGNAL(triggered()), this, SLOT(viewLog()));

    viewErrLogAct->setStatusTip(tr("View error log"));
    connect(viewErrLogAct, SIGNAL(triggered()), this, SLOT(viewErrorLog()));

    viewTransferAct->setStatusTip(tr("View file transfers"));
    connect(viewTransferAct, SIGNAL(triggered()), this, SLOT(viewTransfers()));

//     hideAct->setShortcut ( tr ( "Ctrl+H" ) );
    hideAct->setStatusTip(tr("Hide"));
    connect(hideAct, SIGNAL(triggered()), this, SLOT(hideWindow()));

    winStatusAct->setStatusTip(tr("Status Bar"));
    connect(winStatusAct, SIGNAL(triggered()), this, SLOT(windowStatusBar()));

//     checkAct->setShortcut ( tr ( "Ctrl+U" ) );
    checkAct->setStatusTip(tr("Check program updates..."));
    connect(checkAct, SIGNAL(triggered()), this, SLOT(checkUpdates()));

    contentAct->setStatusTip(tr("Contents..."));
    connect(contentAct, SIGNAL(triggered()), this, SLOT(contens()));

//     aboutAct->setShortcut ( tr ( "Ctrl+A" ) );
    aboutAct->setStatusTip(tr("About HTTraQt Website Copier..."));
    connect(aboutAct, SIGNAL(triggered()), this, SLOT(about()));

    aboutQtAct->setStatusTip(tr("About Qt"));
    connect(aboutQtAct, SIGNAL(triggered()), this, SLOT(aboutQt()));
}


void HTTraQt::createToolBars()
{
//     fileToolBar()->addToolBar(tr("File"));
//     fileToolBar->addAction(newLetterAct);
//     fileToolBar->addAction(saveAct);
//     fileToolBar->addAction(printAct);
//
//     editToolBar = addToolBar(tr("Edit"));
//     editToolBar->addAction(undoAct);
}


void HTTraQt::createStatusBar()
{
    statusBar()->showMessage(tr("Ready"));
}


void HTTraQt::getOptions()
{
    QString fname;
    if (currentProject.length() > 0) {
        fname = currentWorkDir + "/" + currentProject +"/hts-cache/linprofile.ini";

        if (QFile::exists(fname) == true) {
            currentOptionsFile = fname;
            readSettings(false); // global
        } else {
            fname = "";
            readSettings(true); // project
        }
    }

    OptionsDialog *oDia = new OptionsDialog(this);

    delete oDia;
}


QString translateString(const QString mess)
{
    if (mess.length() == 0) {
        return "";
    }

    QString trMes = mess;
    if (mainWidget->translateTable.size() == 0)
        return mess;

    for (QStringList::Iterator iter = mainWidget->translateTable.begin(); iter != mainWidget->translateTable.end(); ++iter) {
        if (mess == (*iter)) {
            iter++;
            trMes = (*iter);
            break;
        }
    }

    trMes.replace("&amp;", "&");
    return trMes;
}



void HTTraQt::resetDefaultOptions()
{
    prOptions.clear();

    // with default settings
    prOptions = {
        {"Near", INTEGER, 0},
        {"ParseAll", INTEGER, 1},
        {"Test", INTEGER, 0},
        {"HTMLFirst", INTEGER, 0},
        {"Dos", INTEGER, 0},
        {"ISO9660", INTEGER, 0},
        {"NoErrorPages", INTEGER, 0},
        {"NoExternalPages", INTEGER, 0},
        {"NoPwdInPages", INTEGER, 0},
        {"NoQueryStrings", INTEGER, 0},
        {"NoPurgeOldFiles", INTEGER, 0},
        {"Build", INTEGER, 0},
        {"WildCardFilters", TEXT, "+*.png +*.gif +*.jpg +*.css +*.js -ad.doubleclick.net/* -mime:application/foobar"},
        {"Depth", INTEGER, 32},
        {"ExtDepth", INTEGER, 0},
        {"CurrentAction", INTEGER, 0},
        {"LastAction", INTEGER, 0},
        {"MaxHtml", INTEGER, 0},
        {"MaxOther", INTEGER, 0},
        {"MaxAll", INTEGER, 0},
        {"MaxWait", INTEGER, 0},
        {"MaxTime", INTEGER, 120},
        {"MaxRate", INTEGER, 20000},
        {"MaxConn", INTEGER, 0},
        {"MaxLinks", INTEGER, 0},
        {"Proxy", TEXT, ""},
        {"CurrentUrl", TEXT, ""}, // only one url addr
        {"CurrentURLList", TEXT, ""}, // file
        {"Category", TEXT, ""},
        {"BuildString", TEXT, "%h%p/%n%q.%t"},
//         {"ProxyPort", INTEGER, 80, ""},
        {"UseHTTPProxyForFTP", INTEGER, 1},
        {"PrimaryScan", INTEGER, 3},
        {"Debug", INTEGER, 0},
        {"UserID", TEXT, "Mozilla/5.0 (%s; rv:1.9.8) Firefox/5.0"},
        {"osID", TEXT, "X11; U; Linux i686; I"},
        {"Travel", INTEGER, 1},
        {"GlobalTravel", INTEGER, 0},
        {"RewriteLinks", INTEGER, 0},
        {"Footer", TEXT, "<!-- Mirrored from %s by HTTraQt Website Copier/1.x [Karbofos 2010-2012] %s -->"},
        {"Cache", INTEGER, 1},
        {"TimeOut", INTEGER, 0},
        {"Sockets", INTEGER, 0},
        {"Retry", INTEGER, 3},
        {"KeepAlive", INTEGER, 1},
        {"RemoveTimeout", INTEGER, 0},
        {"RemoveRateout", INTEGER, 0},
        {"RateOut", INTEGER, 1},
        {"StoreAllInCache", INTEGER, 0},
        {"MIMEDefsMime1", TEXT, ""},
        {"MIMEDefsMime2", TEXT, ""},
        {"MIMEDefsMime3", TEXT, ""},
        {"MIMEDefsMime4", TEXT, ""},
        {"MIMEDefsMime5", TEXT, ""},
        {"MIMEDefsMime6", TEXT, ""},
        {"MIMEDefsMime7", TEXT, ""},
        {"MIMEDefsMime8", TEXT, ""},
        {"MIMEDefsExt1", TEXT, ""},
        {"MIMEDefsExt2", TEXT, ""},
        {"MIMEDefsExt3", TEXT, ""},
        {"MIMEDefsExt4", TEXT, ""},
        {"MIMEDefsExt5", TEXT, ""},
        {"MIMEDefsExt6", TEXT, ""},
        {"MIMEDefsExt7", TEXT, ""},
        {"MIMEDefsExt8", TEXT, ""},
        {"NoRecatch", INTEGER, 0},
        {"Log", INTEGER, 1},
        {"Index", INTEGER, 1},
        {"WordIndex", INTEGER, 0},
        {"LogType", INTEGER, 0},
        {"URLHack", INTEGER, 1},
        {"Cookies", INTEGER, 1},
        {"UpdateHack", INTEGER, 1},
        {"ParseJava", INTEGER, 1},
        {"TolerantRequests", INTEGER, 0},
        {"HTTP10", INTEGER, 0},
        {"CheckType", INTEGER, 1},
        {"FollowRobotsTxt", INTEGER, 2},
        {"Port", INTEGER, 21},
//         {"WorkDir", TEXT, ""}
    };
}


void HTTraQt::writeSettings(bool global)
{
    QSettings* s;
    QString fname;
    if (global == true) {
        s = new QSettings("KarboSoft", "HTTraQt");
        s->setValue("pos", pos());
        s->setValue("size", size());
        s->setValue("WorkDir", currentWorkDir);
        s->setValue("LANGUAGE", currentLang);
        s->setValue("LASTPROJ", currentProject);
        int i=0;
        for (QStringList::Iterator iDir = lastDirs.begin(); iDir != lastDirs.end(); iDir++, i++) {
            if (i > 8) { // max last dirs
                break;
            }
            s->setValue("LASDIR"+QString::number(i), (*iDir));
        }
    } else {
        if (currentProject.length() == 0)
            return;

        fname = currentWorkDir + "/" + currentProject + "/hts-cache";
        QDir d(fname);

        if (d.exists() == false) {
            d.mkpath((const QString) fname);
        }

        fname += "/linprofile.ini";
        s = new QSettings(fname, QSettings::IniFormat);
    }

    QVector<options>::iterator iopt;

    for (iopt = prOptions.begin(); iopt != prOptions.end(); ++iopt) {
        if ((*iopt).type == TEXT) {
            s->setValue((*iopt).name, (*iopt).value.toString());
        } else {
            s->setValue((*iopt).name, (*iopt).value.toInt());
        }
    }
}

void HTTraQt::readGUISettings()
{
    QSettings* s;
    s = new QSettings("KarboSoft", "HTTraQt");

    QPoint pos = s->value("pos", QPoint(200, 200)).toPoint();
    QSize size = s->value("size", QSize(840, 640)).toSize();
    resize(size);
    move(pos);
}

void HTTraQt::readSettings(bool global)
{
    QSettings* s;
    QString fname;

    int num;
    QString text;

    if (global == true) {
        currentLang = s->value("LANGUAGE", "English").toString();
        currentProject = s->value("LASTPROJ").toString();

        for (int i=0; i<8; i++) {
            QString d = s->value("LASDIR"+QString::number(i)).toString();
            QDir dr;
            if (d.length() == 0)
                break;
            if (dr.exists(d) == true)
                lastDirs << d;
        }

        currentWorkDir = s->value("WorkDir", QDir::homePath() + "/My Web Sites").toString();
    } else {
        fname = currentWorkDir + "/" + currentProject + "/hts-cache/linprofile.ini";
        if (QFile::exists(fname) == false) { // not exists
            s = new QSettings("KarboSoft", "HTTraQt");
        } else {
            s = new QSettings(fname, QSettings::IniFormat);
        }
    }

    // now reading of settings
    QVector<options>::iterator iopt;

    for (iopt = prOptions.begin(); iopt != prOptions.end(); ++iopt) {
        int tInt;
        QString tStr;
        float tFloat;

        if ((*iopt).type == TEXT) {
            tStr = s->value((*iopt).name, (*iopt).value).toString();
            (*iopt).value = tStr;
            continue;
        }

        if ((*iopt).type == INTEGER) {
            bool iOk;
            tInt = s->value((*iopt).name, (*iopt).value).toInt(&iOk);

            if (iOk == true) {
                (*iopt).value = tInt;
            } else {
                qDebug() << "error: " << (*iopt).name << "has wrong int";
            }

            continue;
        }
    }
}


void HTTraQt::activatePage(int pageNum)
{
    switch (pageNum) {
        case 0: {
            currentTab = 0;
            buttonsWidget->backButton->setEnabled(false);
            buttonsWidget->stopButton->setEnabled(false);
            buttonsWidget->saveButton->setEnabled(false);
            buttonsWidget->nextButton->setEnabled(true);
            break;
        }
        case 1: {
            (*(NewProjTab*)widgets[1]).editBasePath->setText(currentWorkDir);

            currentTab = 1;
            buttonsWidget->backButton->setEnabled(true);
            buttonsWidget->stopButton->setEnabled(false);
            buttonsWidget->saveButton->setEnabled(false);
            buttonsWidget->nextButton->setEnabled(true);
            break;
        }
        case 2: {
            if (currentTab == 1) {   // prüfe, ob die parameter i.o. sind: aus NewProjTab
                if ((*(NewProjTab*)widgets[1]).testIt() == false) {   // projektname muss vorhanden sein
                    return;
                }
            }

            rebuildWorkDirView();

            QString url;
            GetProfile("CurrentUrl", url);
            (*(OptionsTab*)widgets[2]).textEdit->setText(url);

            QString urlFile;
            GetProfile("CurrentURLList", urlFile);
            (*(OptionsTab*)widgets[2]).label1286->setText(urlFile);

            int n;
            GetProfile("LastAction", n);
            (*(OptionsTab*)widgets[2]).label07->setCurrentIndex(n);
            buttonsWidget->backButton->setEnabled(true);

            buttonsWidget->saveButton->setEnabled(true);
            buttonsWidget->stopButton->setEnabled(false);
            buttonsWidget->nextButton->setEnabled(true);
            // wenn projekt existierte, einlesen von diversen settings und url liste.
            currentTab = 2;
            break;
        }
        case 3: {
            if (currentTab == 2) {   // prüfe, ob die parameter i.o. sind: aus OptionsTab
                if ((*(OptionsTab*)widgets[2]).testIt() == false) {    // die url liste muss vorhanden sein
                    QMessageBox::critical(this, "No URL!", "The URL list is not complete!");
                    return;
                }
            }

            writeSettings(true);

            currentTab = 3;

            buttonsWidget->backButton->setEnabled(true);
            buttonsWidget->saveButton->setEnabled(true);
            buttonsWidget->stopButton->setEnabled(false);
            buttonsWidget->nextButton->setEnabled(true);
            buttonsWidget->onSave();
            break;
        }
        case 4: {
            if (currentTab == 3) {   // prüfe, ob die parameter i.o. sind: aus ConfirmTab
                //     if (thirdWidget->testIt() == false)
//       return;
            }

            currentTab = 4;

            buttonsWidget->backButton->setEnabled(true);
            buttonsWidget->saveButton->setEnabled(true);
            buttonsWidget->stopButton->setEnabled(true);
            buttonsWidget->nextButton->setEnabled(false);
            break;
        }
        case 5: {
            currentTab = 5;
            break;
        }
        default:
            break;
    }

    for (int i = 0; i <= 5; i++) {
        if (i == pageNum) {
            widgets[i]->show();
        } else {
            widgets[i]->hide();
        }
    }

    if (pageNum == 4) {
        launch();
    }
}



HTTraQt::~HTTraQt()
{
//     writeSettings();
//     saveHistory();
//     delete printer;
}

bool HTTraQt::readLangDir()
{
    QString lngDirName;

    lngDirName = currentAppDir + "/lang/";

    QDir dir(lngDirName);

    if (dir.exists() == false) {
        lngDirName = currentAppDir + "/language/";

        if (dir.exists(lngDirName) == false) {
            return false;
        }
    }

    langFiles.clear();

    QStringList fList = dir.entryList(QStringList("*.utf"));

    bool found = false;

    langMenu = menuPreferences->addMenu(tr("&Language"));
    langGroup = new QActionGroup(this);

    for (QStringList::Iterator iL = fList.begin(); iL != fList.end(); iL++) {
        QFile fLang(lngDirName + *iL);

        if (fLang.exists() == false) {
            continue;
        }

        if (fLang.open(QIODevice::ReadOnly)) {      //wird eingelesen
            QTextStream stream(&fLang);
            stream.setCodec("UTF-8");
            QString line;

            while (!stream.atEnd()) {
                line = stream.readLine(); // line of text excluding '\n'

                if (line != "LANGUAGE_NAME") {
                    break;
                }

                found = true;

                line = stream.readLine();

                langFiles += (*iL) + ":" + line;
                QAction *tmpAction = new QAction(line, langPrefAct);
                tmpAction->setCheckable(true);
                langGroup->addAction(tmpAction);
                langMenu->addAction(tmpAction);

                if (currentLang == line) {
                    tmpAction->setChecked(true);
                }

                actLangSelect.push_back(tmpAction);
                break;
            }

            fLang.close();

        } else {
            continue;
        }
    }

    connect(langGroup, SIGNAL(triggered(QAction*)), this, SLOT(setLang(QAction*)));

    return (found);
}

void HTTraQt::setLang(QAction* mnu)
{
    QString lngStr;
    mnu = langGroup->checkedAction();

    lngStr = mnu->text();
    currentLang = lngStr;

    if (getLangTable() == false) {
        qDebug() << "setLang" << false;
    };

    QVector<QAction*>::iterator itL;

    disconnect(langGroup, SIGNAL(triggered(QAction*)), this, SLOT(setLang(QAction*)));

    mnu->setChecked(true);

    connect(langGroup, SIGNAL(triggered(QAction*)), this, SLOT(setLang(QAction*)));

    setLangGUI();

//     currentWorkDir = QDir::homePath() + "/My Web Sites";
}


bool HTTraQt::getLangTable()
{
    QString ll;
    QString lang = currentLang;
    QString fileLang = "";

    for (QStringList::Iterator iLang = langFiles.begin(); iLang != langFiles.end(); iLang++) {
        if ((*iLang).contains(":" + lang) > 0) {
            fileLang = *iLang;
            fileLang.remove(":" + lang);
            break;
        }
    }

    if (fileLang == "") {
        return (false);
    }

    QFile langFile(currentAppDir + "/lang/" + fileLang);

    if (langFile.exists() == false) {
        QMessageBox::warning(this, "Error", "Language file not exists!\n\n"
                             + currentAppDir + "/lang/\n\n" + fileLang);
        return (false);
    }


    translateTable.clear();


    if (langFile.open(QIODevice::ReadOnly)) {
        QTextStream stream(&langFile);
        stream.setCodec("UTF-8");

        ll = stream.readLine();
        ll.remove("\n");

        if (ll == "LANGUAGE_NAME") {
            translateTable << ll;
        } else {
            QMessageBox::warning(this, "File error", "File is not a language file!");
            langFile.close();
            return (false);
        }

        while (!stream.atEnd()) {
            ll = stream.readLine();

            ll.remove("\n");
            ll.replace("\\r\\n", "\n");
            ll.replace("\\n", "\n");
            ll.replace("\\\\", "/");
            if (ll.indexOf("C:/") >=0) {
                ll.replace("C:/", QString(QDir::homePath() + "/"));
            }
            translateTable << ll;
        }

        langFile.close();
        return (true);
    }

    return (false);
}


void HTTraQt::setLangGUI()
{
//     qDebug() << currentLang;

    (*(StartTab*)widgets[0]).translate();
    (*(NewProjTab*)widgets[1]).translate();
    (*(OptionsTab*)widgets[2]).translate();
    (*(ConfirmTab*)widgets[3]).translate();
    (*(ProcessTab*)widgets[4]).translate();
    (*(FinalTab*)widgets[5]).translate();

    // actions translate
    translateActions();

    rebuildWorkDirView();
}

void HTTraQt::translateActions(QAction* act, const QString& str)
{
    QString tmp;
    int posTab;
    if (str.length() == 0)
        return;

    posTab = str.indexOf("\\t");
    tmp = translateString(str);

    if (posTab > 0) {
        QString shrtcut = str.mid(posTab+2);
        QStringList tmpC = tmp.split("\\t");
        act->setText(tmpC.at(0));
        act->setShortcut(tr(shrtcut.toLatin1()));
    } else {
        act->setText(tmp);
    }
}

void HTTraQt::translateActions()
{
//     menubar;
    buttonsWidget->translate();

    menuFile->setTitle(translateString("File"));
    translateActions(newProjAct, "New project\\tCtrl+N");
//     newProjAct->setStatusTip ( tr ( "Create a new project" ) );

    translateActions(openProjAct, "&amp;Open...\\tCtrl+O");
//     openProjAct->setStatusTip ( tr ( "Open project" ) );

    translateActions(saveProjAct, "&amp;Save\\tCtrl+S");
//     saveProjAct->setStatusTip ( tr ( "Save project" ) );

    translateActions(delProjAct, "&amp;Delete...");
//     delProjAct->setStatusTip ( tr ( "Delete a project" ) );

    translateActions(browsProjAct, "&amp;Browse sites...");
//     browsProjAct->setStatusTip ( tr ( "Browse exists projects" ) );

    translateActions(exitAct, "Exit");
//     exitAct->setStatusTip ( tr ( "Exit" ) );

    menuPreferences->setTitle(translateString("Preferences"));

    translateActions(loadDefOptAct, "Load options...");
//     loadDefOptAct->setStatusTip ( tr ( "Load default options" ) );

    translateActions(saveOptAct, "Save default options");
//     saveOptAct->setStatusTip ( tr ( "Save default options" ) );

    translateActions(resetOptToDefAct, "Reset to default options");
//     resetOptToDefAct->setStatusTip ( tr ( "Reset to default options" ) );

    translateActions(loadOptAct,  "Load options...");
//     loadOptAct->setStatusTip ( tr ( "Load options..." ) );

    translateActions(recentAct, "Recent file");
//     recentAct->setStatusTip ( tr ( "Recent file" ) );

    translateActions(saveOptAsAct, "Save options as...");
//     saveOptAsAct->setStatusTip ( tr ( "Save options as..." ) );
    langMenu->setTitle(translateString("Language preference..."));

//     langPrefAct->setStatusTip ( tr ( "Language preference..." ));

    menuMirror->setTitle(translateString("Mirror"));

    translateActions(modifyOptAct, "Modify options");
//     modifyOptAct->setStatusTip ( tr ( "Modify options" ) );

    translateActions(pauseOptAct, "Pause transfer");
//     pauseOptAct->setStatusTip ( tr ( "Pause transfer" ) );

    menuLog->setTitle(translateString("Log"));
    translateActions(viewLogAct, "View log");
//     viewLogAct->setStatusTip ( translateString("View log" ) );

    translateActions(viewErrLogAct, "View error log");
//     viewErrLogAct->setStatusTip ( tr ( "View error log" ) );

    translateActions(viewTransferAct,  "View file transfers");
//     viewTransferAct->setStatusTip ( tr ( "View file transfers" ) );

    menuWindow->setTitle(translateString("Window"));

    translateActions(hideAct, "Hide");
//     hideAct->setStatusTip ( tr ( "Hide" ) );

//     winStatusAct->setStatusTip ( tr ( "Status Bar" ) );

    menuHelp->setTitle(translateString("Help"));
    translateActions(checkAct, "Check program updates...");
//     checkAct->setStatusTip ( tr ( "Check program updates..." ) );

//     contentAct->setStatusTip ( tr ( "Contents..." ) );

    translateActions(aboutAct, "About HTTraQt");
//     aboutAct->setStatusTip ( tr ( "About HTTraQt Website Copier..." ) );

//     aboutQtAct->setStatusTip ( tr ( "About Qt" ) );
}


void HTTraQt::newProject()
{
}

void HTTraQt::openProject()
{
}

void HTTraQt::saveProject()
{
}


void HTTraQt::deleteProject()
{
}


void HTTraQt::browseSites()
{
}

void HTTraQt::recent()
{
}



void HTTraQt::quit()
{
//   QMessageBox::information(this, "hghg", "ghg");
    writeSettings(true);
    writeSettings(false);

    qApp->quit();
}

void HTTraQt::loadDefaultOptions()
{
}

void HTTraQt::saveDefaultOptions()
{
}

void HTTraQt::resetToDefault()
{
}

void HTTraQt::loadOptions()
{
}

void HTTraQt::saveOptionsAs()
{
}


void HTTraQt::modifyOptions()
{
}


void HTTraQt::pauseTransfer()
{
}

void HTTraQt::viewLog()
{
}

void HTTraQt::viewErrorLog()
{
}

void HTTraQt::viewTransfers()
{
}

void HTTraQt::hideWindow()
{
}

void HTTraQt::windowStatusBar()
{
}

void HTTraQt::splitWindow()
{
}

void HTTraQt::checkUpdates()
{
}

void HTTraQt::contens()
{
}

void HTTraQt::closeEvent(QCloseEvent* ce)
{
//     saveHistory();
    writeSettings(true);
    writeSettings(false);

    ce->accept();
    return;
}

void HTTraQt::aboutQt()
{
    QMessageBox::aboutQt(this, PROGRAM_NAME);
}

void HTTraQt::about()
{
    AboutDialog *ad;
    ad = new AboutDialog();
//     ad->setlang(&currentLang);
// ad->label1171->setText("");

    ad->exec();
    delete ad;
}

// modif RX 10/10/98 pour gestion des , et des tabs
void HTTraQt::StripControls(QString &st)
{
    st.simplified();
    st.replace("  ", " ");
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


// Ecriture profiles
void HTTraQt::profile_code(QString& from)
{
    from.replace("%%", "%");    // delete double entries
    from.replace("%", "%%");
    from.replace("\r", "%0d");
    from.replace("\n", "%0a");
    from.replace("\t", "%09");
}

void HTTraQt::profile_decode(QString& from)
{
    from.replace("%0d", "\r");
    from.replace("%0a", "\n");
    from.replace("%09", "\t");
    from.replace("%%", "%");
}

void HTTraQt::SetProfile(QString variName, int &val)
{
    QVector<options>::iterator iopt;
    if (variName.length() < 1) {
        return;
    }
    for (iopt = prOptions.begin(); iopt != prOptions.end(); ++iopt) {
        if ((*iopt).name == variName) {
            if ((*iopt).type != INTEGER) {
                qDebug() << "Wrong type!" << (*iopt).name;
                break;
            }
            (*iopt).value = val;
            break;
        }
    }
}

void  HTTraQt::SetProfile(QString variName, QString &val)
{
    QVector<options>::iterator iopt;
    if (variName.length() < 1) {
        return;
    }
    for (iopt = prOptions.begin(); iopt != prOptions.end(); ++iopt) {
        if ((*iopt).name == variName) {
            if ((*iopt).type != TEXT) {
                qDebug() << "Wrong type!" << (*iopt).name;
                break;
            }
            (*iopt).value = val;
            break;
        }
    }
}

void HTTraQt::GetProfile(QString variName, int &val)
{
    QVector<options>::iterator iopt;

    if (variName.length() < 1) {
        return;
    }

    for (iopt = prOptions.begin(); iopt != prOptions.end(); ++iopt) {
        if ((*iopt).name == variName) {
            if ((*iopt).type != INTEGER) {
                qDebug() << "Wrong type!" << (*iopt).name;
                break;
            }
            val = (*iopt).value.toInt();
            break;
        }
    }
}

void HTTraQt::GetProfile(QString variName, QString &val)
{
    QVector<options>::iterator iopt;

    if (variName.length() < 1) {
        return;
    }
    for (iopt = prOptions.begin(); iopt != prOptions.end(); ++iopt) {
        if ((*iopt).name == variName) {
            if ((*iopt).type != TEXT) {
                qDebug() << "Wrong type!" << (*iopt).name;
                break;
            }
            val = (*iopt).value.toString();
            break;
        }
    }
}


void HTTraQt::getMainOptionsFromGUI()
{
    QString str;
    QStringList sList;
    int val;

// str = firstWidget->label1027->currentText();
// SetProfileString(mainOptions, "Category", str);
    str = (*(OptionsTab*)widgets[2]).textEdit->toPlainText() /*.text()*/;
    SetProfile("CurrentUrl", str);

    str.replace("\n", " ");
//   qDebug() << "set current" << str;
    // interprate the combobox
    val = (*(OptionsTab*)widgets[2]).label07->currentIndex();
    str = (*(OptionsTab*)widgets[2]).comb01;
    sList = str.split("\n");
    str = sList.at(val);
    SetProfile("CurrentAction", val);

    //end of combobox
    str = (*(OptionsTab*)widgets[2]).label1286->text();
    SetProfile("CurrentURLList", str);
}

void HTTraQt::cmdArgumentsOptions()
{
    QString st;
    int n;
    int n1;
    QChar choixdeb;
    int action;
    int laction;

    cmdOpt = "-";
    GetProfile("CurrentAction", action);
    GetProfile("LastAction", laction);

    QString array;
    array = "wWgY!i";

    choixdeb = array.at(action);

    if (action > 4) {
        if (action == laction)
            choixdeb = 'i';
        else
            choixdeb = '/';
    }

    if (choixdeb != 'W')
        cmdOpt += "q";

    if (choixdeb == '/')
        cmdOpt += "i";
    else if (choixdeb != '!')
        cmdOpt += choixdeb;

    GetProfile("Depth", n);

    if (n != 0) {
        cmdOpt += ("r" + QString::number(n));         // max timeout
    }

    GetProfile("ExtDepth", n);

    if (n != 0) {
        cmdOpt += ("%e" + QString::number(n));         // max timeout
    }

    if (choixdeb == '/') {
        cmdOpt += "C1";
    } else {
        GetProfile("Cache", n);

        if (!n) {
            cmdOpt += "C0";
        } else {
            cmdOpt += "C2";
        }
    }

    GetProfile("NoRecatch", n);

    if (n != 0) {
        cmdOpt += "%n";
    }

    GetProfile("Test", n);

    if (n == 1) {
        cmdOpt += "t";
    }

    GetProfile("ParseAll", n);

    if (n == 1) {
        cmdOpt += "%P";
    } else {
        cmdOpt += "%P0";
    }

    GetProfile("Near", n);

    if (n == 1) {
        cmdOpt += "n";
    }

    GetProfile("NoExternalPages", n);

    if (n != 0) {
        cmdOpt += "x";
    }

    GetProfile("NoPurgeOldFiles", n);

    if (n != 0) {
        cmdOpt += "X0";
    }

    GetProfile("NoPwdInPages", n);

    if (n != 0) {
        cmdOpt += "%x";
    }

    GetProfile("NoQueryStrings", n);

    if (n != 0) {
        cmdOpt += "%q0";
    }

    GetProfile("FollowRobotsTxt", n);

    if (n > 0) {
        cmdOpt += ("s" + QString::number(n));
    }

    GetProfile("Cookies", n);

    if (n > 0) {
        cmdOpt += "b0";
    }/* else {
        cmdOpt += "b1";
    }*/

    GetProfile("CheckType", n);

//     if (n > 0) {
    cmdOpt += ("u" + QString::number(n));
//     }

    GetProfile("ParseJava", n);

    if (n == 0) {
        cmdOpt += "j0";
    } /*else {
        cmdOpt += "j1";
    }*/

    GetProfile("StoreAllInCache", n);

    if (n != 0) {
        cmdOpt += "k";
    }

    GetProfile("LogType", n);

    if (n == 1) {
        cmdOpt += "z";
        // if windebug += "%H"
    } else if (n == 2) {
        cmdOpt += "Z";
        // if windebug += "%H"
    }

    GetProfile("HTTP10", n);

    if (n != 0) {
        cmdOpt += "%h";
    }


    GetProfile("TolerantRequests", n);

    if (n > 0) {
        cmdOpt += "%B";
    }

    GetProfile("UpdateHack", n);

    if (n > 0) {
        cmdOpt += "%s";
    }

    GetProfile("URLHack", n);

    if (n > 0) {
        cmdOpt += "%u";
    } else {
        cmdOpt += "%u0";
    }

    if (choixdeb != 'g') {
        QString bld;
        GetProfile("BuildString", st);

        if (action != 2) {   // i.O.
            GetProfile("Build", n);

            if (n >= 0 && n <= 5) {
                bld = "N" + QString::number(n);
            } else if (n >= 6 && n <= 11) {
                bld = "N10" + QString::number(n - 6);
            } else if (n == 12) {
                bld = "N99";
            } else if (n == 13) {
                bld = "N199";
            } else if (n == 14) {
                bld = ("-N \"" + st + "\"");
            }
        }

        if (bld.at(0) == '-') {
            cmdOpt += " " + bld + " -";
        } else {
            if (bld.length() >0) {
                cmdOpt += bld;
            }
        }
    }

    GetProfile("Dos", n);

    if ((n & 1) > 0) {
        cmdOpt += "L0";
    } else if ((n & 2) > 0) {
        cmdOpt += "L2";
    }

    GetProfile("Index", n);

    if (!n) {
        cmdOpt += "I0";
    }

    GetProfile("WordIndex", n);

    if (!n) {
        cmdOpt += "%I0";
    } else {
        cmdOpt += "%I";
    }

    GetProfile("HTMLFirst", n);

    if (n == 1) {
        cmdOpt += "p7";
    }

    GetProfile("PrimaryScan", n);      // filter

    if (n >= 0 && n <= 2) {
        cmdOpt += "p" + QString::number(n);
    } else if (n == 3) {   /* default */
        GetProfile("HTMLFirst", n1);

        if (!n1) {
            cmdOpt += "p3";
        }
    } else {
        if (n == 4) {
            cmdOpt += "p7";
        }
    }

    GetProfile("Travel", n);

    if (n == 0) {
        cmdOpt += "S";
    } else if (n == 1) {
        cmdOpt += "D";
    } else if (n == 2) {
        cmdOpt += "U";
    } else if (n == 3) {
        cmdOpt += "B";
    }

    //
    GetProfile("GlobalTravel", n);

    if (n == 0) {
        cmdOpt += "a";
    } else if (n == 1) {
        cmdOpt += "d";
    } else if (n == 2) {
        cmdOpt += "l";
    } else if (n == 3) {
        cmdOpt += "e";
    }

    //
    GetProfile("RewriteLinks", n);

    if (n == 0) {
        cmdOpt += "K0";
    } else if (n == 1) {
        cmdOpt += "K";
    } else if (n == 2) {
        cmdOpt += "K3";
    } else if (n == 3) {
        cmdOpt += "K4";
    }

    //sizemax
    GetProfile("MaxAll", n);

    if (n > 0) {
        cmdOpt += ("M" + QString::number(n));
    }

    //pausebytes
    GetProfile("MaxWait", n);

    if (n > 0) {
        cmdOpt += ("G" + QString::number(n));
    }

    GetProfile("MaxHtml", n);


    GetProfile("MaxOther", n1);

    if (n > 0 ||  n1 > 0) {
        cmdOpt += "m";

        if (n1 > 0) {
            cmdOpt += QString::number(n);
        } else {
            cmdOpt += "0";
        }

        if (n > 0) {
            cmdOpt += ("," + QString::number(n));
        } else {
            cmdOpt += ",0";
        }
    }

    GetProfile("Sockets", n);

    if (n > 0) {
        cmdOpt += ("c" + QString::number(n));
    }


    GetProfile("TimeOut", n);

    if (n > 0) {
        cmdOpt += ("T" + QString::number(n));
    }

    GetProfile("RateOut", n);

    if (n > 0) {
        cmdOpt += ("J" + QString::number(n));
    }

    GetProfile("Retry", n);

    if (n > 0) {
        cmdOpt += ("R" + QString::number(n));
    }

    int a = 0;
    GetProfile("RemoveTimeout", n);

    if (n > 0) {
        a += 1;
    }

    GetProfile("RemoveRateout", n);

    if (n > 0) {
        a += 2;
    }

    cmdOpt += ("H" + QString::number(a));

    GetProfile("KeepAlive", n);

    if (n > 0) {
        cmdOpt += "%k";
    } else {
        cmdOpt += "%k0";
    }

    GetProfile("Log", n);

    if (n != 0) {
        cmdOpt += "f2";
    } else {
        cmdOpt += "Q";
    }

    GetProfile("NoErrorPages", n);

    if (n > 0) {
        cmdOpt += "o0";
    }

    // wait time, if entered
    QString hh, mm, ss;
    bool okHH, okMM, okSS;
    int  intHH, intMM, intSS;

    hh = (*(ConfirmTab*)widgets[3]).label1135->text();
    mm = (*(ConfirmTab*)widgets[3]).label1067->text();
    ss = (*(ConfirmTab*)widgets[3]).label1068->text();
    intHH = hh.toInt(&okHH);
    if (intHH <0 || intHH >23) okHH = false;
    intMM = mm.toInt(&okMM);
    if (intMM <0 || intMM >59) okMM = false;
    intSS = ss.toInt(&okSS);
    if (intSS <0 || intSS >59) okSS = false;
    if (okHH == true && okMM == true && intSS == true) {
        cmdOpt += "#u" +QString::number(intHH*3600+intMM*60+intSS);
    }
    //
    GetProfile("MaxTime", n);

    if (n > 0) {
        cmdOpt += ("E" + QString::number(n));         // max timeout
    }

    GetProfile("MaxRate", n);

    if (n > 0) {
        cmdOpt += ("A" + QString::number(n));         // max rate
    }

    maxConnections = 0;

    GetProfile("MaxConn", n);

    if (n > 0) {
        cmdOpt += ("%c" + QString::number(n));      // max connections
        maxConnections = n;
    }

    GetProfile("MaxLinks", n);

    if (n > 0) {
        cmdOpt += ("#L" + QString::number(n));         // max links
    }

    GetProfile("UseHTTPProxyForFTP", n);

    if (n > 0) {
        cmdOpt += "%f";
    } else {
        cmdOpt += "%f0";
    }

    cmdOpt += "#f";  // flush


    QString os;
    GetProfile("UserID", st);
    GetProfile("osID", os);

    if (st.length() > 0) {
        if (st.contains("%s")) {
            st.replace("%s", os);
        }

        cmdOpt += (" -F \"" + st +"\" ");
    }

    GetProfile("Footer", st);

    if (st.length() > 0) {
        QString stTmp = st;
        stTmp.remove("<!-- ");
        stTmp.remove(" -->");
        cmdOpt += (" -%F \"" + stTmp+ "\" ");
    }

    GetProfile("Proxy", st);

    if (st.length() > 0) {
        GetProfile("Port", n);
        cmdOpt += (" -P " + st + ":" + QString::number(n));
    }

    // lang iso

    QString lng_iso = translateString("LANGUAGE_ISO");
    if (lng_iso.length() > 0) {
        cmdOpt +=  " -%l \"" +lng_iso;
        if (lng_iso != "en") cmdOpt += ", en";
        cmdOpt += ", *\"";
    }
    // end of lang

    if (choixdeb == '!') {
        cmdOpt += " --testlinks";
    } else if (choixdeb == 'Y') {
        cmdOpt += " --mirrorlinks";
    }

    QString url, urllist;
    GetProfile("CurrentUrl", url);
    url.replace("\n", "");
    url.simplified();

    GetProfile("CurrentURLList", urllist);

    if (url.length() == 0 && urllist.length() == 0) {
        // nothong to download
        return;
    }

    cmdOpt += " \"" + url+"\"";

    if (urllist.length() > 0) {
        cmdOpt += (" -%L \"" + urllist + "\"");
    }

    if (currentProject.length() > 0) {
        cmdOpt += " -O1 \"" + currentWorkDir +"/" +currentProject +"/\"";
    }

    GetProfile("WildCardFilters", st);

    if (st.length() > 0) {
        cmdOpt += (" " + st);
    }

    for (a = '1'; a < '9'; a++) {
        QString st1, st2;
        GetProfile(("MIMEDefsMime" + a), st1);
        GetProfile(("MIMEDefsExt" + a), st2);

        if (st1.length() > 0 && st2.length() > 0) {
            cmdOpt += (" --assume " + st2 + "=" + st1);
        }
    }

    // clean
    StripControls(cmdOpt);

}


void HTTraQt::setMainOptionsToGUI()
{
    QString str;
    QStringList sList;
    int val;

    readSettings(true);
// GetProfileString(mainOptions, "Category", str);
//   str = firstWidget->label1027->Text();
    GetProfile("CurrentUrl", str);
    str.replace(" ", "\n");
//   qDebug() << "get current url" << str;
    (*(OptionsTab*)widgets[2]).textEdit->setText(str);

    str = (*(OptionsTab*)widgets[2]).comb01;
    sList = str.split("\n");
    GetProfile("CurrentAction", val);
//   val =0;
//   for (val = 0; val < sList.size(); val++){
//     if (sList.at(val) == str)
//       break;
//   }
    (*(OptionsTab*)widgets[2]).label07->setCurrentIndex(val);

    GetProfile("CurrentURLList", str);
    (*(OptionsTab*)widgets[2]).label1286->setText(str);
}



int HTTraQt::EngineHtmlPreprocess(char** html, int* len, const char* url_address, const char* url_file)
{
#if 0
    ATLTRACE(__FUNCTION__ " : preprocessing %s%s (%d bytes)\r\n", url_address, url_file, *len);
#endif
    return 1;
}

int HTTraQt::EngineHtmlPostProcess(char** html, int* len, const char* url_address, const char* url_file)
{
#if 0
    ATLTRACE(__FUNCTION__ " : postprocessing %s%s (%d bytes)\r\n", url_address, url_file, *len);
    //char *old = *html;
    //*html = hts_strdup(*html);
    //hts_free(old);
#endif
    return 1;
}

void htinfo_link_detected(QString chaine)
{
//   kMirrorViewGlobal->links->setText( chaine );
}

// zeigt die textinfo an (url), verschiebt textinformation runter 12->13, 11->12...
void htinfo_state_url(char* chaine)
{

    /*  if ( strcmp( chaine, listurl[0]) == 0)
      {
    */
}


void HTTraQt::EngineFilesave(const char* file)
{
}

void HTTraQt::EngineFilesave2(const char* adr, const char* fil, const char* save, int is_new, int is_modified, int not_updated)
{
//  ATLTRACE(__FUNCTION__ " : saving %s%s as %s (new=%d, modified=%d, notupdated=%d)\r\n", adr, fil, save, is_new, is_modified, not_updated);
}

void htinfo_bytes_saved(QString chaine)
{
//   kMirrorViewGlobal->saved->setText ( chaine );
}

void htinfo_time(QString chaine)
{
//   kMirrorViewGlobal->time->setText ( chaine );
//   kMirrorViewGlobal->time->update();
}

void htinfo_files_written(QString chaine)
{
//   kMirrorViewGlobal->written->setText ( chaine );
}

void htinfo_transfer_rate(QString chaine)
{
//   kMirrorViewGlobal->rate->setText ( chaine );
}

void htinfo_files_updated(QString chaine)
{
//   kMirrorViewGlobal->files->setText ( chaine );
}

void htinfo_active_connections(QString chaine)
{
//   kMirrorViewGlobal->TextLabel11->setText ( chaine );
}

void htinfo_errors(QString chaine)
{
//   kMirrorViewGlobal->errors->setText ( i18n ( chaine ) );
}

bool HTTraQt::RemoveEmptyDir(QString path)
{
    if (QMessageBox::question(this, "remove", "are you sure?") == QMessageBox::No) {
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
            QMessageBox::warning(this, "Error", "Any subdirectory not empty!");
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


int  HTTraQt::EngineLinkdetected(char* link)
{
}


// Reconstruire index g�n�ral!
void HTTraQt::BuildTopIndex(bool check_empty)
{
#if 0
    CWaitCursor wait;
//if (toptemplate_header && toptemplate_body && toptemplate_footer) {
    {
        TStamp t_start = mtime_local();
        char path[HTS_URLMAXSIZE * 2];
        strcpybuff(path, CShellApp_app->end_path);

        /* Build top index */
        httrackp *opt = hts_create_opt();
        TStamp t_opt = mtime_local();
        opt->log = opt->errlog = NULL;
        hts_buildtopindex(opt, path, "");
        hts_free_opt(opt);
        TStamp t_build = mtime_local();

        /* Check empty dirs and build .whtt */
// FILE* fpo=fopen(fconcat(path,"/index.html"),"wb");
//if (fpo) {
        {
            // verif_backblue(opt, path);    // g�n�rer gif
            //
            // Header
            //fprintf(fpo,toptemplate_header,
            //  "<!-- Mirror and index made by HTTrack Website Copier/"HTTRACK_VERSION" "HTTRACK_AFF_AUTHORS" -->"
            //  );
            // chargement de la liste
            WIN32_FIND_DATA find;
            HANDLE h = FindFirstFile(CShellApp_app->end_path + "*.*", &find);

            if (h != INVALID_HANDLE_VALUE) {
                QString to_delete = "";

                do {
                    if (!(find.dwFileAttributes  & (FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_HIDDEN)))
                        if (strcmp(find.cFileName, ".."))
                            if (strcmp(find.cFileName, "."))
                                if (find.dwFileAttributes  & FILE_ATTRIBUTE_DIRECTORY) {
                                    int r;
                                    r = CheckDirInfo(CShellApp_app->end_path + find.cFileName);

                                    if ((r >= 0) && (r <= 3)) {       /* vide, fichiers vides etc */
                                        to_delete += (CShellApp_app->end_path + find.cFileName + "\n");

                                    } else {    /* non vide */
                                        char iname[HTS_URLMAXSIZE * 2], iname2[HTS_URLMAXSIZE * 2];
                                        strcpybuff(iname, CShellApp_app->end_path);
                                        strcatbuff(iname, find.cFileName);
                                        strcatbuff(iname, "\\");
                                        strcpybuff(iname2, iname);
                                        strcatbuff(iname, "index.html");
                                        strcatbuff(iname2, "\\hts-cache\\linprofile.ini");

                                        if (fexist(iname)) {
                                            char hname[HTS_URLMAXSIZE * 2];
                                            strcpybuff(hname, find.cFileName);
                                            escape_check_url(hname);
                                            // Body
                                            //fprintf(fpo,toptemplate_body,
                                            //  hname,
                                            //  find.cFileName
                                            //  );
                                        }

                                        if ((fexist(iname)) || (fexist(iname2))) {
                                            // v�rifier existence de .whtt
                                            strcpybuff(iname, CShellApp_app->end_path);
                                            strcatbuff(iname, find.cFileName);
                                            strcatbuff(iname, ".whtt");

                                            if (!fexist(iname)) {
                                                FILE* fp = fopen(iname, "wb");

                                                if (fp) {
                                                    fclose(fp);
                                                }
                                            }

                                        }
                                    }

                                } else {  /* effacer .whtt qui ne pointent vers rien */
                                    QString iname = CShellApp_app->end_path + find.cFileName;

                                    if (iname.Right(5).CompareNoCase(".whtt") == 0) {
                                        QString rname = iname.Left(iname.GetLength() - 5) + "\\index.html";
                                        QString rname2 = iname.Left(iname.GetLength() - 5) + "\\hts-cache\\linprofile.ini";

                                        if ((!fexist((char*) LPCTSTR(rname))) && (!fexist((char*) LPCTSTR(rname2)))) {
                                            remove(iname);
                                        }
                                    }
                                }

                } while (FindNextFile(h, &find));

                FindClose(h);

                if (check_empty) {
                    while (to_delete.length() > 0) {
                        int pos = to_delete.Find('\n');

                        if (pos) {
                            QString path = to_delete.Left(pos);
                            to_delete = to_delete.Mid(pos + 1);
                            QString str;
                            str.Format(LANG_DELETEEMPTYCONF, path);

                            if (AfxMessageBox(str, MB_OKCANCEL) == IDOK) {
                                /* �liminer au besoin le .whtt */
                                DeleteFile(path + ".whtt");

                                if (!RemoveEmptyDir(path)) {
                                    AfxMessageBox(LANG_ERRORDEL);
                                }
                            }

                        } else {
                            to_delete = "";
                        }
                    }
                }
            }

            // Footer
            //fprintf(fpo,toptemplate_footer,
            //  "<!-- Mirror and index made by HTTrack Website Copier/"HTTRACK_VERSION" "HTTRACK_AFF_AUTHORS" -->"
            //  );
            //fclose(fpo);
        }

        TStamp t_end = mtime_local();
        TStamp l_opt = t_opt - t_start;
        TStamp l_build = t_build - t_opt;
        TStamp l_dir = t_end - t_build;
//QString a;
//a.Format("opt=%dms build=%dms dir=%dms", (int)l_opt, (int)l_build, (int)l_dir);
//(void) AfxMessageBox(a, MB_OK);
    }


    /*
    if (toptemplate_header)
      freet(toptemplate_header);
    if (toptemplate_body)
      freet(toptemplate_body);
    if (toptemplate_footer)
      freet(toptemplate_footer);
    */
#endif
}
