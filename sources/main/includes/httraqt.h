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

#include "version.h"

#include <atomic>

#include <QMainWindow>
#include <QWidget>
#include <QCloseEvent>
#include <QStringList>
#include <QString>

#include <QFileSystemModel>


#include <QPixmap>
#include <QMessageBox>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QThread>
#include <QTimer>

#include <QPointer>
#include <QDialog>
#include <QList>
#include <QModelIndex>
#include <QMutex>
#include <QObject>
#include <QSet>
#include <QUrl>
#include <QVariant>
#include <QVector>
#include <QGroupBox>
#include <QLabel>
#include <QToolButton>
#include <QDesktopServices>

using namespace std;


#ifndef HTTRAQ_H
#define HTTRAQ_H


// #include "../../icons/main.h"

#include "translator.h"
#include "catalogs.h"
#include "enginelog.h"
#include "options.h"
#include "loginbundle.h"
#include "htsbrowserlogin.h"
#include "relogin.h"
#include "mirrorend.h"

#include "ui_mainForm.h"

class QScrollArea;
class StartTab;
class NewProjTab;
class OptionsTab;
class ConfirmTab;
class ProgressTab;
class FinalTab;

#define PROGRAM_NAME        "HTTraQt"
#define PROGRAM_FULL_NAME   "HTTraQt Website Copier v.%s"
#define PROGRAM_TITLE       "HTTraQt Website Copier"

#define LAST_ACTION         6

/// Is @p a "Continue interrupted download" or "Update existing download"?
inline bool isContinueAction(int a)
{
    return a == LAST_ACTION || a == LAST_ACTION - 1;
}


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
class QActionGroup;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;
class QEvent;
class QMenu;
class QTextEdit;
class LogDialog;


struct t_StatsBuffer {
    QString name;
    QString file;
    QString strStatus;
    int slot = -1;      // slot and id: cancel key for httrack master
    unsigned int id = 0;
    QString url_adr;
    QString url_fil;
    qint64 size = 0;
    qint64 sizeTotal = 0; // -1: busy bar (receiving, length unknown); 0: nothing to show
    int offset = 0;
    QString details; // the text of the transfer details window
};


struct ProjectRef;

class MessageBox: public cTranslator
{
    public:
        /// Shows a modal box with Yes and No for a Question, or OK otherwise, and returns the button clicked.
        /// Enter presses @p defaultButton of a Question, so pass No before data loss.
        /// Outside Windows, a non-empty @p verb labels Yes, and No reads @p keep, or Cancel when @p keep is empty.
        static int exec(QWidget *parent, const QString &title, const QString &text, QMessageBox::Icon icon,
                        QMessageBox::StandardButton defaultButton = QMessageBox::Yes, const QString &verb = QString(),
                        const QString &keep = QString());
        /// Shows the error @p text with @p words in place of its %1, in a plain-text box that scrolls, and waits for OK.
        static void execWords(QWidget *parent, const QString &title, const QString &text, const QString &words);
        /// Shows @p above, the scrolling list @p words and @p below, and returns true if the user answers Yes. No is the default.
        static bool askWords(QWidget *parent, const QString &title, const QString &above, const QString &words, const QString &below);
        /// Asks the question @p text with the buttons @p verb and Cancel, Cancel the default, and returns true if the user picks @p verb.
        static bool confirm(QWidget *parent, const QString &title, const QString &text, const QString &verb);
        /// Asks @p above over the scrolling list @p words, as confirm() does.
        static bool confirmWords(QWidget *parent, const QString &title, const QString &above, const QString &words, const QString &verb);
    private:
        static int wordsBox(QWidget *parent, const QString &title, QStyle::StandardPixmap iconId, const QString &aboveText,
                            const QString &words, const QString &belowText, const QString &verb = QString());
};


class DirModel : public QFileSystemModel
{
    public:
        QVariant headerData ( int section, Qt::Orientation orientation, int role ) const override;
};

class BrowserLoginHost;
struct LoginSessionEnd;

/// The quit command says "Exit" on Windows, as in WinHTTrack, and "Quit" elsewhere.
#ifdef Q_OS_WIN
inline constexpr int quitCommandId = _EXIT;
inline constexpr char quitCommandLetter = 'x';
#else
inline constexpr int quitCommandId = _QUIT_VERB;
inline constexpr char quitCommandLetter = 'Q';
#endif

class HTTraQt: public QMainWindow, public Ui::MainWindow, public cTranslator, public cOptions
{
        Q_OBJECT

    public:
        HTTraQt(QWidget* parent = nullptr, Qt::WindowFlags flags = Qt::WindowType::Widget);
        bool rebuildWorkDirView();
        void activatePage(int pagenum);
        void onQuit();
        bool getLangTable();
        // This asks for the GUI language once, and a dismissed dialog still stores the current language.
        void offerLanguage();
        /// Asks for the GUI language in a list, for macOS's Preferences item.
        void chooseLanguage();
        /// The Preferences item, which only the macOS menus show.
        QAction *macPrefsAct = nullptr;
        /// Only the macOS Window menu shows Minimize and Zoom.
        QAction *minimizeAct = nullptr;
        QAction *zoomAct = nullptr;
        /// Window > Show project tree, on every system.
        QAction *treeAct = nullptr;
        /// The menu reopens the tree at this width, and 0 means its size hint.
        int treeWidth = 0;
        void setLangGUI();
        void translateActions();
        void translateActions(QAction* act, int id);
        /// Gives Alt letters to the wizard pages and the buttons under them, keeping off the menu bar's letters.
        /// Call it after a page's texts change.
        void wizardMnemonics();
        void launch();
        void getMainOptionsFromGUI();
        void setMainOptionsToGUI();
        void initSInfo();

        void readGUISettings();
        void readSettings(bool global);
        /// Saves the options to the global settings, or to the open project. Returns false, after telling the user, if the project file was not saved.
        bool writeSettings(bool global);
        /// Saves the options to the profile @p fileName, never through a link. Returns false, after telling the user, if it fails.
        bool saveOptionsTo(const QString &fileName);
        void writeGUISettings();

        void clearStatsBuffer();
        void getOptions();
        void onEndMirror();
        bool checkContinue(bool msg);
        /// Asks the user, then adds URLS to the running mirror.
        void addDroppedUrls(const QStringList &urls);
        /// Opens the project @p path names (see projectFromPath()) at its options page and lists it first in the recent projects, or in a new HTTraQt
        /// after the project page. Returns false and shows an error if it is not found.
        bool openProjectPath(const QString &path);
        /// Starts another HTTraQt with @p args and returns false if it did not start.
        static bool startWindow(const QStringList &args);
        /// Starts another HTTraQt for New and Open. Tests replace it.
        bool (*windowStarter)(const QStringList &args) = startWindow;
        /// Must a window hidden in the tray stay there at the end of a mirror, because showing it would lose this state?
        static bool staysInTrayAtMirrorEnd(Qt::WindowStates state);
        /// Asks, then trashes the project at PATH (.whtt or folder), or deletes it after a second question. Forgets its login.
        void deleteProjectPath(const QString &path);
        /// Asks once, then trashes each project of @p paths. One message at the end lists those not deleted.
        void deleteProjectPaths(const QStringList &paths);
        /// Writes the open project's .whtt file and puts it first in the recent projects.
        void rememberProject();
        /// Puts @p whtt first in the recent projects, as WinHTTrack does for every project it opens.
        void addToRecent(const QString &whtt);
        /// Sets the window title to "@p text - [project.whtt]", or "[New project]" before a project is chosen, as WinHTTrack does.
        void showTitle(const QString &text);
        /// Puts the program name and the current project in the window title.
        void showProjectTitle();
        /// Puts the first line of the end text for @p end in the window title.
        void showEndTitle(MirrorEnd end);
        /// Empties the wizard pages, loads the default options and shows the welcome page, as WinHTTrack's new wizard does.
        void restartWizard();
        /// Is a wizard page past the welcome page and before the mirror shown?
        bool inWizard() const;
        /// Would leaving the wizard lose a typed project name, URLs or options?
        bool wizardInputChanged() const;
        /// Do the URL page or the options differ from what the wizard loaded?
        bool urlsOrOptionsChanged() const;
        /// Asks before Quit or Cancel drops changed wizard input. Returns true when nothing changed or the user discards.
        bool discardWizardInput();
        /// Returns the first line of the translated text @p textId.
        static QString endLine(int textId);
        /// Returns the value of @p key saved in the profile of the project folder @p dir, or "" if it has none.
        static QString profileValue(const QString &dir, const QString &key);
        /// Opens a URL in the browser and returns false when none opened. Tests replace it.
        bool (*urlOpener)(const QUrl &url) = QDesktopServices::openUrl;
        /// Opens @p url in the browser, or says that no browser opened.
        void openInBrowser(const QUrl &url);
        /// Opens help page @p url in the browser, or says over @p parent (default: this window) that the help was not found.
        void openHelp(const QUrl &url, QWidget *parent = nullptr);
        /// Makes F1 in @p dialog open help page @p url, as WinHTTrack's dialogs do.
        void addHelpKey(QWidget *dialog, const QUrl &url);
        /// Shows the HTTrack logo on @p banner, and makes a click on it open www.httrack.com, as WinHTTrack's banner does.
        void linkBanner(QToolButton *banner);
        bool eventFilter(QObject *watched, QEvent *event) override;
        /// Shows folder @p dir in the project tree.
        void setDirViewRoot(const QString &dir);

    public slots:
        void pauseTransfer();
        void onStopAll();
        void refreshDirModel();
        void viewLog();
        void viewErrorLog();

    protected:
        void closeEvent(QCloseEvent *event) override;
        /// Enter that no control used presses Next, because Next is WinHTTrack's default button.
        void keyPressEvent(QKeyEvent *event) override;
        void dragEnterEvent(QDragEnterEvent *event) override;
        void dragMoveEvent(QDragMoveEvent *event) override;
        /// Opens each dropped file as a project, as WinHTTrack's main frame does.
        void dropEvent(QDropEvent *event) override;

    private slots:
        void threadFinished();
        void newProject();
        void openProject();
        void deleteProject();
        void openRecent(QAction *act);
        void browseSites();
        /// As in WinHTTrack, a double-clicked .whtt opens as a project and any other file in its own program.
        /// A file that is not a web page, an image, a style sheet or a text asks first.
        void openTreeItem(const QModelIndex &index);
        /// Switches panes, as WinHTTrack's F6 does. An empty or closed tree is skipped.
        void switchPane();
        /// Opens or closes the project tree pane, so that no splitter drag is needed.
        void showTree(bool on);
        void setLang(QAction* mnu);
        /// Asks during a mirror, or before dropping changed wizard input. A running mirror stops first.
        void quit();
        void loadDefaultOptions();
        void saveDefaultOptions();
        void resetToDefault();
        void loadOptionsFromFile();
        void saveOptionsAs();
        void modifyOptions();
        void setOptions();
        void viewTransfers();
        /// Lets Tab reach the tree only when it shows rows, because an empty tree shows no focus.
        void updateDirViewFocus();
        void hideWindow();
        void restoreWindow();
        /// Shows a window hidden in the tray without taking the focus, and asks for the user's attention.
        void showFromTrayQuietly();
        /// Saves the window settings and stops the mirror when the desktop session ends.
        void sessionEnding();
        /// The tray Exit quits in the wizard, and elsewhere acts as the Stop button.
        void trayExit();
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
        /// Rebuilds the index.html of @p baseDir, which lists its projects. Call it only when no mirror runs.
        void buildTopIndex(const QString &baseDir);
        /// Forgets the login of the project in PROJECTDIR: its held logins, its bundles and its browser profile.
        void forgetProjectLogin(const QString &projectDir);
        /// Opens a login window on START for the open project. ONFINISHED gets its end.
        /// Returns its id, or 0 after telling the user why it did not open.
        hts_browser_login_id openLoginWindow(const QUrl &start, const std::function<void(const LoginSessionEnd &)> &onFinished);
        /// Why did a login window not open? @p result is an HTS_BL_RESULT_* code.
        static QString loginOpenError(int32_t result);
        /// Returns why browser login cannot be used now, or "" when it can.
        QString loginUnavailable();
        /// Does this run have a browser login backend at all?
        bool hasLoginBackend() const;
        /// Picks the browser login backend: the system one, else the in-process one. Tests pass a fake.
        void pickLoginBackend(const QString &library, hts_browser_login_get_fn inProcess);
        /// Picks the system login library, else the built-in browser. Call it once.
        void pickDefaultLoginBackend();
        /// Closes the login windows and drops their profiles, before the application ends.
        void finishLogins();

        /// Crawl thread: queues a login wall and tells the GUI thread. Returns true when the crawl must pause.
        bool postRelogin(const ReloginRequest &request);
        /// Flashes the window and asks whether to log in again at @p open. Returns true for Yes.
        bool askRelogin(const QUrl &open);
        /// Is the challenge hook installed for this crawl? Set before the crawl thread starts.
        bool reloginOn = false;

    private:
        /// Each sets up its wizard page before activatePage() shows it. False keeps the current page.
        void enterStartPage();
        void enterProjectPage();
        bool enterOptionsPage();
        bool enterConfirmPage();
        bool enterProgressPage();
        /// Focuses the control WinHTTrack starts page @p pageNum in, if it has one.
        void focusPage(int pageNum);
    public:
        /// Is this Return or keypad Enter, with no modifier and not held down?
        static bool isPlainEnter(const QKeyEvent *event);
    private:
        /// Shows the first reason the mirror must not start, and returns false. Returns true when it may start.
        bool launchChecksPass();
        /// When the menu item is checked, beeps and asks for attention.
        void notifyMirrorEnd();
        /// Opens the log window of the current project, brings an open one to the front, or says it has no log.
        void showLogWindow(bool errors);
        QPointer<LogDialog> logWindow; // the open log window, as WinHTTrack keeps one
        QString logWindowDir;
        /// Handles the next queued login wall: asks, opens the browser, rewrites the bundle, reloads it.
        /// Resumes the crawl when none is left.
        void nextRelogin();
        /// Writes the new login over its bundle, and asks the engine to reload the bundles.
        void rewriteRelogin(const ReloginRequest &request, const LoginBundle &login);
        /// Drops every login wall, closes the browser and resumes the crawl.
        void abortRelogin();
        ReloginQueue reloginQueue;
        int reloginGeneration = 0;  ///< bumped by abortRelogin(), so stale callbacks do nothing
        hts_browser_login_id reloginWindow = 0;
        BrowserLoginHost *loginHost;
        QString loginLibraryRefused;  ///< why the system login library was refused, or ""
        QPointer<QDialog> optionsWindow;  ///< the "Change options" dialog while it is open
        QTimer *reloginTimer = nullptr;
        QList<LoginBundle> heldLogins;
        QString heldLoginsDir;  ///< the project folder the held logins were made for
        /// Drops the held logins, bundles, address suffixes and login cookies of the project in PROJECTDIR.
        /// Never call it during the project's mirror, which reads those files.
        void dropProjectLogins(const QString &projectDir);
        /// Removes the suffix of the deleted bundles among FILES from PROJECTDIR's addresses and saved profile, as the engine
        /// refuses missing bundles. The address list file stays, because another project may share it.
        void dropBundleSuffixes(const QString &projectDir, const QSet<QString> &files);
        friend struct LoginProbe;  // addurllogin_test
        friend struct LoginHostProbe;  // loginhost_test
        friend struct LoginTestProbe;  // logintest_helpers.h
        friend struct A11yProbe;  // a11ykeys_test
        /// Sets cookiesJar for the next mirror, or warns when the cookies file cannot be copied.
        void prepareCookiesJar();
        /// Sets bundleDir to the project folder when it holds a login bundle, else clears it.
        void updateBundleDir();
        void createTrayIcon();
        void gOptions(bool d);
        /// Fills the recent projects menu from the settings, leaving out projects that are gone.
        void rebuildRecentMenu();
        /// Sets the macOS roles of every menu bar item, so Qt never guesses them from the translated text.
        void setMenuRoles();
        void createActions();
        void createStatusBar();
        /// Returns the status bar text shown when no other message is up.
        QString idleStatus() const;
        /// Returns the project folder this window holds, or "" if New and Open may reuse the window.
        QString heldProjectDir() const;
        /// Should @p event, a drag or a drop on this window, open projects? Pages with their own drop target refuse it.
        bool takesProjectDrop(const QDropEvent *event) const;



    public:
        QPixmap mainpix;
        QTimer *timerProgressUpdate;
        QTimer *timerDirRefresh;
        enum Page { StartPage, NewProjPage, OptionsPage, ConfirmPage, ProgressPage, FinalPage, PageCount }; // index in widgets[]
        QWidget *widgets[PageCount] = {};
        StartTab *startTab() const;
        NewProjTab *newProjTab() const;
        OptionsTab *optionsTab() const;
        ConfirmTab *confirmTab() const;
        ProgressTab *progressTab() const;
        FinalTab *finalTab() const;
        buttonPanel* buttonsWidget;

        int  m_todo;

    private:
        /// The wizard input that leaving the wizard loses.
        struct WizardInput {
            QString urls;
            QString urlList;
            int action = 0;
            /// The options without the keys that the URL page's widgets hold until the page is left.
            QMap<QString, QVariant> options;
            bool operator==(const WizardInput &o) const;
        };
        /// Reads the URL page's widgets and the options.
        WizardInput wizardInput() const;
        /// Does the project page name a project with no profile and no mirror, so that leaving the wizard loses the name?
        bool projectNameIsNew() const;
        /// The wizard input as loaded, for urlsOrOptionsChanged().
        WizardInput wizardSnapshot;
        void snapshotWizardInput();
        /// The wizard sets it on restart and on project load, so that the URL page takes a new snapshot.
        bool wizardSnapshotDue = true;
        /// Does @p project hold the mirror in use, past the project page?
        bool projectInUse(const ProjectRef &project) const;
        /// Must Delete skip @p project, because it is in use, protected, or has nothing to delete?
        bool deleteRefused(const ProjectRef &project) const;
        /// May Delete still take @p project, as asked when its folder was @p takes?
        bool deleteStillAllowed(const ProjectRef &project, bool takes) const;
        /// Closes the deleted project if @p wasOpen.
        void projectDeleted(bool wasOpen);
        /// Rebuilds the top index of each of @p bases that HTTrack wrote.
        void rebuildTopIndexes(QStringList bases);
        QStringList lastDirs;
        QVector<QAction*> actLangSelect;
        QMenu *langMenu;
        QMenu *recentMenu = nullptr;
        QAction* restAct;
        QAction* trayExitAct;
        QAction* trayAboutAct;
        QActionGroup* langGroup;
        //         int dictFormat; // 0 no file, 1 old, 2 new
        // System tray icon
        // System tray menu
        QMenu* trayIconMenu = nullptr;

    public:
        QThread* mth;
        /// The engine's arguments, without argv[0]. launch() sets them before the engine thread starts.
        QStringList engineArgs;
        /// Has the engine ended? The engine thread sets it and the GUI thread reads it.
        std::atomic<bool> termine{false};
        /// Was Stop pressed? The GUI thread sets it, and launch() clears it before the engine thread starts.
        std::atomic<bool> soft_term_requested{false};
        /// Was Stop pressed a second time? The engine thread reads it, and then ends the mirror at once.
        std::atomic<bool> termine_requested{false};
        /// Is File > Pause transfer ticked? The crawl thread reads it while the engine is paused.
        std::atomic<bool> pauseHeld{false};
        bool quitConfirmed = false;
        /// Has a project name passed the project page? File > New then starts a second program.
        bool projectChosen = false;
        /// Holds the project folder named on the project page when Back left it, as WinHTTrack keeps the name.
        QString typedProjectDir;
        /// Holds the folder whose options the wizard shows, so Back then Next does not reload them.
        QString wizardOptionsDir;
        /// Do the options shown come from a project's profile, not from the user? It is WinHTTrack's options_from_project.
        bool optionsFromProject = false;
        /// Do the URL page's URLs and action come from a project's profile? It is WinHTTrack's url_page_from_project.
        bool urlPageFromProject = false;
        /// Was the wizard restarted, so the project page must not show the last project?
        bool wizardRestarted = false;
        /// The project folder whose saved action the URL page last showed.
        QString actionProject;
        httrackp *global_opt;
        int currentTab;
        QSystemTrayIcon* trayIcon = nullptr;
        /// Scrolls the wizard page when the screen is too small for it.
        QScrollArea *pagesScroll = nullptr;

        /*static*/
        t_InpInfo SInfo;
        t_StatsBuffer StatsBuffer[NStatsBuffer]; // interface to progres tab


        QVector<LangCatalog> catalogs;
        DirModel dModel;
        Qt::FocusPolicy dirViewFocus = Qt::StrongFocus;

        QMutex mutex;
        EngineLog engineLog;
        QString currentOptionsFile;
        QStringList helpDirs;
        QString currentLang;
};

#endif
