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
#define PROGRAM_NAME        "HTTraQt v.1.0 rc1"
#define PROGRAM_VERSION     "<b>v.1.0 rc1 (06 nov 2012)</b>"
#define PROGRAM_FULL_NAME   "HTTraQt Website Copier v.1.0 rc1 (Qt4 based)"


#define _NR_CONN            "N# connections"
#define _TIMEOUTS           "TimeOut(s)"
#define _RETRIES            "Retries"
#define _MAX_RATE           "Maximum transfer rate"
#define _MIN_RATE           "Minimum transfer rate"
#define _KEEP_ALIVE         "Persistent connections (Keep-Alive)"
#define _CANCEL_TIMEOUT     "Cancel all links from host if timeout occurs"
#define _CANCEL_SLOW        "Cancel all links from host if too slow"
#define _CHECK_DOC_TYPE     "Check document type"
#define _SPIDER             "Spider"
#define _ACCEPT_COOK        "Accept cookies"
#define _PARSE_JAVA         "Parse java files"
#define _UPDATE_HACK        "Update hack (limit re-transfers)"
#define _URL_HACK           "URL hacks (join similar URLs)"
#define _TOL_REQ            "Tolerant requests (for servers)"
#define _FORCE_OLD          "Force old HTTP/1.0 requests (no 1.1)"
#define _NEVER              "Never"
#define _IF_UNKN_EXCEPT     "If unknown (except /)"
#define _IF_UNKN            "If unknown"
#define _NO_ROBOTS_RUL      "no robots.txt rules"
#define _ROBOTS_EXCEPT      "robots.txt except wizard"
#define _FOLLOW_ROBOTS      "follow robots.txt rules"
#define _BROWS_ID           "Browser identity"
#define _OS_ID              "Operation system Identity"
#define _HTML_FOOT          "HTML footer"
#define _STRUCT_TYPE        "Structure type (how links are saved)"
#define _DOS_NAMES          "DOS names (8+3)"
#define _NO_ERR_PAG         "No error pages"
#define _NO_EXTERAL         "No external pages"
#define _HIDE_PASS          "Hide passwords"
#define _HIDE_QUERY         "Hide query strings"
#define _NOT_PURGE          "Do not purge old files"
#define _ISO9660_NAMES      "ISO9660 names (CDROM)"
#define _BUILD              "Build"
#define _ONLY_EXPERTS       "These options should be modified only exceptionally"
#define _PRIM_SCAN          "Primary Scan Rule"
#define _TRAVEL_MODE        "Travel mode"
#define _GLOBAL_TRAVEL      "Global travel mode"
#define _REWRITE_LINKS      "Rewrite links: internal / external"
#define _JUST_SCAN          "Just scan"
#define _STRORE_HTML        "Store html files"
#define _STORE_NON_HTML     "Store non html files"
#define _STORE_ALL          "Store all files (default)"
#define _HTML_FIRST         "Store html files first"
#define _SAME_DIR           "Stay in the same directory"
#define _CAN_DOWN           "Can go down (default)"
#define _CAN_UP             "Can go up"
#define _CAN_BOTH           "Can both go up & down"
#define _STAY_SAME_ADDR     "Stay on the same address (default)"
#define _STAY_SAM_DOM       "Stay on the same domain"
#define _STAY_SAME_LEVEL    "Stay on the same top level domain"
#define _EVERYWHERE         "Go everywhere on the web"
#define _REL_ABS_URI        "Relative URI / Absolute URL (default)"
#define _ABS_URL            "Absolute URL / Absolute URL"
#define _ABS_URI            "Absolute URI / Absolute URL"
#define _ORIG_URL           "Original URL / Original URL"
#define _USE_CACHE          "Use a cache for updates and retries"
#define _DEBUG_MODE         "Activate Debugging Mode (httraq.log)"
#define _MAX_FROM_ROOT      "Maximum mirroring depth from root address"
#define _MAX_EXTERNAL       "Maximum mirroring depth for external/forbidden addresses (0, that is, none, is the default)"
#define _MAX_SIZE_HTML      "Max size of any HTML file (B)"
#define _MAX_SIZE_NHTML     "Max size of any non-HTML file"
#define _SIZE_LIMIT         "Size limit"
#define _PAUSE_DOWN         "Pause after downloading.."
#define _MAX_TIME           "Max time"
// #define _MAX_RATE       "Max transfer rate"
#define _MAX_CONN_SEC       "Max connections / seconds"
#define _MAX_LINKS          "Maximum number of links"
#define _ALL_LINKS_MATCH    "All links will match"
#define _GET_NHTML          "Get non-HTML files related to a link, eg external .ZIP or pictures"
#define _TEST_LINKS         "Test all links (even forbidden ones)"
#define _GET_HTML_FIRST     "Get HTML files first!"
#define _NORMAL             "normal"
#define _EXTENDED           "extended"
#define _DEBUG              "debug"
#define _MIME_ASSOC         "Type/MIME associations"
#define _FILE_TYPES         "File types:"
#define _MIME_ID            "MIME identity:"
#define _PROX_ADDR          "Proxy address:"
#define _PRIM_SCAN          "Primary Scan Rule"
#define _PROX_PORT          "Proxy port:"
#define _LOGIN              "Login"
#define _PASS               "Password"
// #define _HIDE_PASS    "Hide password"
#define _USE_PROXY          "Use proxy for ftp transfers"
#define _USE_WILDCARDS      "Use wildcards to exclude or include URLs or links.\nYou can put several scan strings on the same line.\nUse spaces as separators.\n\nExample: +*.zip -www.*.com -www.*.edu/cgi-bin/*.cgi"
#define _CRITERION          "Criterion"
#define _STRING             "String"
#define _TIP_GIF            "Tip: To have ALL GIF files included, use something like +www.someweb.com/*.gif. \n(+*.gif / -*.gif will include/exclude ALL GIFs from ALL sites)"
#define _CARD_FILTER        "WildCardFilters"
#define _ADD_SCAN_RULE      "Add Scan Rule"
#define _EXCL_LINKS         "Exclude links"
#define _INCL_LINKS         "Include link(s)"
#define _FILE_WITH_EXT      "File names with extension:"
#define _FILE_CONT          "File names containing:"
#define _THIS_FILE          "This file name:"
#define _FOLDER_CONT        "Folder names containing:"
#define _THIS_FOLDER        "This folder name:"
#define _LINKS_DOM          "Links on this domain:"
#define _LINKS_DOM_CONT     "Links on domains containing:"
#define _LINKS_THIS_HOST    "Links from this host:"
#define _LINKS_CONT         "Links containing:"
#define _THIS_LINK          "This link:"
#define _ALL_LINKS          "ALL LINKS"
#define _STORE_CACHE        "Store ALL files in cache"
#define _NO_REDOWNLOAD      "Do not re-download locally erased files"
#define _CREATE_LOG         "Create Log files"
#define _MAKE_INDEX         "Make an index"
#define _MAKE_WORD_INDEX    "Make a word database"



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



// #define OPT_GUI    0
// #define OPT_INTERN 1


struct options {
    QString name;
    short   type; // TEXT or INTEGER. if not number, default text
    QVariant value;
//     QString _txt;
};


// struct mainWindowText {
//     QString I32; //"Test all links (even forbidden ones)";
//     QString I32b; //"Get non-HTML files related to a link, eg external .ZIP or pictures");
//     QString I32c;// "Get HTML files first!");
// };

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

        void SetProfile(QString variName, int &val);
        void SetProfile(QString variName, QString &val);

        void GetProfile(QString variName, int &val);
        void GetProfile(QString variName, QString &val);

        void getOptions();
        void resetDefaultOptions();
        bool RemoveEmptyDir(QString path);
//     void RunMain ( httrackp *opt, int argc, char** argv );
        void BuildTopIndex(bool check_empty);

        // --------------------
    public slots:
        void displayOutputMsg();
        void displayProgressMsg();
        void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
//         int  check_continue(char* pathlog);
        bool treeItemClicked(const QModelIndex &m);

//     private:
//         int  EngineHtmlPreprocess(char** html, int* len, const char* url_address, const char* url_file);
//         int  EngineHtmlPostProcess(char** html, int* len, const char* url_address, const char* url_file);

//         void EngineFilesave(const char* file);
//         void EngineFilesave2(const char* adr, const char* fil, const char* save, int is_new, int is_modified, int not_updated);


//         int  EngineLinkdetected(char* link);

        // --------------------

    protected:
        void closeEvent(QCloseEvent *event);

    private slots:
//  void initSettingsGUI();
//   void load( const QString &fileName );
//   void save();
//   void saveAs();
//     void print();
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
