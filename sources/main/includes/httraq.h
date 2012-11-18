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

#ifndef HTTRAQ_H
#define HTTRAQ_H

#include "../../icons/main.h"
#include "lang.h"

using namespace std;

#include <QMainWindow>
#include <QCloseEvent>
#include <QStringList>
#include <QString>
#include <QTreeView>
#include <QTime>
#include <QtGui>

#include "buttonPanel.h"
#include "AboutDialog.h"
#include "NewProjTab.h"
#include "OptionsTab.h"
#include "../../options/includes/OptionsDialog.h"
#include "StartTab.h"
#include "ConfirmTab.h"
#include "ProgressTab.h"
#include "FinalTab.h"
#include "ui_mainForm.h"


// #define HTS_URLMAXSIZE      4096
#define PROGRAM_NAME        "HTTraQt v.1.0 rc2"
#define PROGRAM_VERSION     "<b>v.1.0 rc2 (13 nov 2012)</b>"
#define PROGRAM_FULL_NAME   "HTTraQt Website Copier v.1.0 rc2 (Qt4 based)"



/* Location */
// extern char* WhttLocation;
#define WHTT_LOCATION(a) WhttLocation=(a)

#ifndef HTS_DEF_FWSTRUCT_lien_back
#define HTS_DEF_FWSTRUCT_lien_back

// typedef struct lien_back lien_back;
#endif

// #define NSTATSBUFFER 32
#define NStatsBuffer     14
#define MAX_LEN_INPROGRESS 40

#include "htinterface.h"

class QAction;
class QMenu;
class QTextEdit;
class NewProjTab;
class OptionsTab;
class ConfirmTab;
class ProcessTab;
class OptionsDialog;
class FinalTab;
class StartTab;
class MainWindow;
class buttonPanel;



struct options {
    QString name;
    short   type; // TEXT or INTEGER. if not number, default text
    QVariant value;
};


typedef struct {
    QString name;
    QString file;
    QString state;
    QString url_sav;    // pour cancel
    QString url_adr;
    QString url_fil;
    long long int size;
    long long int sizetot;
    int offset;
    int back;
    int actived;    // pour disabled
} t_StatsBuffer;


QString translateString(const QString id);

class HTTraQt: public QMainWindow, public Ui_MainWindow
{
        Q_OBJECT

    public:
        HTTraQt(QWidget* parent = 0, Qt::WindowFlags flags = 0);
        ~HTTraQt();
        bool rebuildWorkDirView();
        void activatePage(int pagenum);

        bool getLangTable();
        void setLangGUI();
        void translateActions();
        void translateActions(QAction* act, const QString& str);
        void launch();
        bool checkContinue(QString projectDir);
        void getMainOptionsFromGUI();
        void setMainOptionsToGUI();

        void readGUISettings();
        void readSettings(bool global);
        void writeSettings(bool global);
        void writeGUISettings(void);
        void endMirror();

        void SetProfile(QString variName, int &val);
        void SetProfile(QString variName, QString &val);

        void GetProfile(QString variName, int &val);
        void GetProfile(QString variName, QString &val);

        void getOptions();
        void resetDefaultOptions();
        bool RemoveEmptyDir(QString path);
        void BuildTopIndex(bool check_empty);

    public slots:
        void displayOutputMsg();
        void displayProgressMsg();
        void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
//         int  check_continue(char* pathlog);
        bool treeItemClicked(const QModelIndex &m);


    protected:
        void closeEvent(QCloseEvent *event);

    private slots:
        void saveProject();
        void newProject();
        void openProject();
        void deleteProject();
        void browseSites();
        void recent();
        void setLang(QAction* mnu);
        void quit();
        void loadDefaultOptions();
        void saveDefaultOptions();
        void resetToDefault();
        void loadOptions();
        void saveOptionsAs();
        void modifyOptions();
        void pauseTransfer();
        void viewLog();
        void viewErrorLog();
        void viewTransfers();
        void hideWindow();
        void windowStatusBar();
        void splitWindow();
        bool readLangDir();
        void checkUpdates();
        void contens();
        void about();
        void aboutQt();

    private:
        bool getStrOption(const QString optName, QString& ret);
        bool getIntOption(const QString optName, int& ret);
        void createActions();
//   void createMenus();
        void createToolBars();
        void createStatusBar();

        void cmdArgumentsOptions();
        void StripControls(QString& st);
        QString change(char* chaine, char c);
        void profile_code(QString& from);
        void profile_decode(QString& from);

//   private:
        void contextMenuEvent(QContextMenuEvent *);

    public:
        QWidget *widgets[6];
        QVector<options> prOptions;

        buttonPanel* buttonsWidget;

    private:
        QString filename;

        QString agumentsLine;
        QStringList lastDirs;
        QVector<QAction*> actLangSelect;
        QMenu *langMenu;
        QActionGroup* langGroup;

    public:
        QStringList lst;
//         int maxSockets;
//         bool soft_term_requested;
        char* argv[256];
        short argc;
        QProcess* process;
        QString cmdOpt;

        // flag de termination
        int termine;
        static int arretbrutal;
        int termine_requested;
        int shell_terminated;
        bool use_show;
        int soft_term_requested;
        httrackp *global_opt;
        bool inprogress;
        int currentTab;
        int maxConnections;
        /*static*/
        t_InpInfo SInfo;
        t_StatsBuffer StatsBuffer[NStatsBuffer];
        QStringList translateTable;
        QString currentProject;
        QStringList langFiles;
        QDirModel model;

//     struct mainWindowText mainText;
        QMutex mutex;
        QString currentOptionsFile;
        QString defaultOptionsFile;
        QString currentWorkDir;
        QString currentAppDir;
        QString currentLang;
};

#endif
