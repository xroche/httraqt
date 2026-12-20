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

using namespace std;

#include "version.h"

#include <QMainWindow>
#include <QWidget>
#include <QCloseEvent>
#include <QStringList>
#include <QString>

#if USE_QT_VERSION == 6
#include <QFileSystemModel>
#else
#include <QDirModel>
#endif


#include <QPixmap>
#include <QMessageBox>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QPointer>
#include <QtGui>
#include <QGroupBox>
#include <QtCore/QSharedMemory>


#ifndef HTTRAQ_H
#define HTTRAQ_H


// #include "../../icons/main.h"

#include "translator.h"
#include "enginelog.h"
#include "options.h"
#include "loginbundle.h"
#include "relogin.h"

#include "ui_mainForm.h"


#define PROGRAM_NAME        "HTTraQt"
#define PROGRAM_FULL_NAME   "HTTraQt Website Copier v.%s (Qt4/Qt5 based)"

#define LAST_ACTION         6

/* Location */
#define WHTT_LOCATION(a) WhttLocation=(a)

#ifndef HTS_DEF_FWSTRUCT_lien_back
#define HTS_DEF_FWSTRUCT_lien_back

#endif

#ifdef __cplusplus
extern "C"
{
#endif

// #include "includes/htinterface.h"


#include <httrack-library.h>
#include <htsglobal.h>
#include <htswrap.h>
#include <htsopt.h>
#include <htsdefines.h>


#ifdef __cplusplus
}
#endif


#define NStatsBuffer     14
#define MAX_LEN_INPROGRESS 40

#include "htinterface.h"


class buttonPanel;
class QAction;
class QMenu;
class QTextEdit;


struct hInfo {
    QString name;
    QString tInfo;
    int num;
};



typedef struct {
    QString name;
    QString file;
    QString strStatus;
    QString url_sav;    // cancel key for httrack 3.52.0
    int slot;           // slot and id: cancel key for httrack master
    unsigned int id;
    QString url_adr;
    QString url_fil;
    qint64 size;
    qint64 sizeTotal;
    int offset;
    int actived;    // pour disabled
} t_StatsBuffer;


class MessageBox: public cTranslator
{
    public:
        static int exec(void* p, const QString &title, const QString &text, int ticon);
};


#if USE_QT_VERSION == 6
class DirModel : public QFileSystemModel
{
    public:
        QVariant headerData ( int section, Qt::Orientation orientation, int role ) const;
};
#else
class DirModel : public QDirModel
{
    public:
        QVariant headerData ( int section, Qt::Orientation orientation, int role ) const;
};
#endif

class MyThread : public QThread
{
    public:
        void run();
};


class HTTraQt: public QMainWindow, public Ui::MainWindow, public cTranslator, public cOptions
{
        Q_OBJECT

    public:
        HTTraQt(QWidget* parent = 0, Qt::WindowFlags flags = Qt::WindowType::Widget);
        ~HTTraQt();
        bool rebuildWorkDirView();
        void activatePage(int pagenum);
        void onCancelAll();
        void onQuit();
        bool getLangTable();
        void setLangGUI();
        void translateActions();
        void translateActions(QAction* act, int id);
        void launch();
        void getMainOptionsFromGUI();
        void setMainOptionsToGUI();
        void initSInfo();

        void readGUISettings();
        void readSettings(bool global);
        void writeSettings(bool global);
        void writeGUISettings(void);

        void clearStatsBuffer(void);
        void setFontForWidgets(void);
        void getOptions();
        void onEndMirror();
        bool checkContinue(bool msg);
        void afterChangepathlog();
        //         void resetDefaultOptions();
        bool RemoveEmptyDir(QString path);

    public slots:
        void pauseTransfer();
        void onStopAll();
        void displayOutputMsg();
        void displayProgressMsg();
        void processFinished(int exitCode, QProcess::ExitStatus exitStatus);
        //         void resizeTabs(QResizeEvent* re);
        void refreshDirModel();

    protected:
        void closeEvent(QCloseEvent *event);
        //         void changeEvent(QEvent* re);

    private slots:
        void threadFinished();
        void newProject();
        void browseSites();
        void setLang(QAction* mnu);
        void quit();
        void loadDefaultOptions();
        void saveDefaultOptions();
        void resetToDefault();
        void loadOptionsFromFile();
        void saveOptionsAs();
        void selectFontSize(QAction* mnu);
        void modifyOptions();
        void setOptions();
        void viewLog();
        void viewErrorLog();
        void viewTransfers();
        void hideWindow();
        void restoreWindow();
        //         void createFontSizeMenu();
        bool readLangDir();
        void checkUpdates();
        void contens();
        void stepByStep();
        void about();
        void aboutQt();
        void iconActivated(QSystemTrayIcon::ActivationReason reason);

    public:
        /// Keeps a browser login until the mirror starts or the project is saved, replacing an earlier one of the same name.
        void holdLogin(const LoginBundle &login);
        /// Writes the held logins into the project's bundle folder, and drops them. Call it only when the user launches or saves.
        /// It writes nothing when the project folder is no longer the one they were made for.
        void writeLoginBundles();

        /// Queues a login wall the crawl paused on, and tells the GUI thread. Crawl thread, before the engine pauses.
        void postRelogin(const ReloginRequest &request);
        /// Is the challenge hook installed for this crawl? Set before the crawl thread starts.
        bool reloginOn = false;
        ReloginGate reloginGate;

    private:
        /// Starts on the queued login walls unless one is already open.
        void pumpRelogin();
        /// Takes the next queued login wall: asks, opens the browser, rewrites the bundle, reloads it.
        /// Resumes the crawl when none is left.
        void nextRelogin();
        /// Writes the new login over its bundle, and asks the engine to reload the bundles.
        void rewriteRelogin(const ReloginRequest &request, const LoginBundle &login);
        /// Drops every login wall, closes the browser and resumes, for a stop or the end of the mirror.
        void abortRelogin();
        /// Sets the engine's pause flag from the user's pause and a pending login.
        void applyPause();
        QMutex reloginMutex;  ///< guards the queue, the busy flag, and the pause decided from them
        QList<ReloginRequest> reloginQueue;
        bool reloginBusy = false;   ///< a login wall is being handled, so the crawl stays paused
        int reloginGeneration = 0;  ///< bumped by abortRelogin(), so stale callbacks do nothing
        QPointer<QDialog> reloginWindow;
        QTimer *reloginTimer = nullptr;
        QList<LoginBundle> heldLogins;
        QString heldLoginsDir;  ///< the project folder the held logins were made for
        /// Returns the open project's folder, or "" when no project is open.
        QString currentProjectDir() const;
        /// Sets cookiesJar for the next mirror, or warns when the cookies file cannot be copied.
        void prepareCookiesJar();
        /// Sets bundleDir to the project's bundle folder when it holds a bundle, else clears it.
        void updateBundleDir();
        void createTrayIcon();
        void renameOldToNew();
        void convertTranslateFiles();
        QString sizeToText(qint64 s);
        void gOptions(bool d);
        QString getLocaleString();
        int  removeFolder(QDir &dir);
        bool getStrOption(const QString optName, QString &ret);
        bool getIntOption(const QString optName, int &ret);
        void createActions();
        void createToolBars();
        void createStatusBar();

        //         void cmdArgumentsOptions();

        QString change(char* chaine, char c);
        bool checkInstanceRuns();

        void contextMenuEvent(QContextMenuEvent *);

    public:
        QPixmap *mainpix;
        QPixmap *mainicon;
        QTimer *timerProgressUpdate;
        QTimer *timerDirRefresh;
        QWidget *widgets[6];
        //         QVector<options> prOptions;
        //         QMap<QString, OptStruct> prOptions;
        buttonPanel* buttonsWidget;

        int  m_todo;

    private:
        QSharedMemory *_singular;
        QString filename;

        MyThread* mth;
        QString agumentsLine;
        QStringList lastDirs;
        QVector<QAction*> actLangSelect;
        QVector<QAction*> actFSizeSelect;
        QMenu *langMenu;
        QAction* restAct;
        QActionGroup* langGroup;
        //         int dictFormat; // 0 no file, 1 old, 2 new
        // System tray icon
        // System tray menu
        QMenu* trayIconMenu = nullptr;

    public:
        QStringList lst;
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
        QFont sysFont;
        short fontSize;
        QString programStyleSheet;
        QSystemTrayIcon* trayIcon = nullptr;

        /*static*/
        t_InpInfo SInfo;
        t_StatsBuffer StatsBuffer[NStatsBuffer]; // interface to progres tab


        QStringList langFiles;
        DirModel dModel;

        QMutex mutex;
        EngineLog engineLog;
        QString currentOptionsFile;
        QString defaultOptionsFile;
        QString helpDir;
        QString langDir;
        QString currentLang;
};

#endif
