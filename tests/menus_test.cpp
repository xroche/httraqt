// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The menus, the help links and the banner must act as WinHTTrack's do.

#include <algorithm>
#include <cstdio>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStatusTipEvent>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTest>
#include <QToolButton>
#include <QTimer>
#include <QTranslator>
#include "httraqt.h"
#include "menuitems.h"
#include "version.h"
#include "versionfull.h"
#include "AboutDialog.h"
#include "buttonPanel.h"
#include "InsertUrlDialog.h"
#include "OptionsDialog.h"
#include "OptionsTab.h"
#include "StartTab.h"
#include "altletter.h"
#include "engineinfo.h"
#include "qmwriter.h"

static int failures = 0;
static QStringList boxes;
static QList<QWidget *> boxParents;
static QList<QUrl> opened;
static bool browserWorks = true;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static bool fakeOpener(const QUrl &url)
{
    opened << url;
    return browserWorks;
}

// Checks that @p banner is a named button that opens www.httrack.com by mouse and by keyboard.
static void checkBanner(QToolButton *banner, const char *where)
{
    const QList<QUrl> site{QUrl("https://www.httrack.com")};
    expect(banner->accessibleName() == "HTTrack Website Copier: Open Source offline browser", qPrintable(QString(where) + " banner has the logo's text as name"));
    expect((banner->focusPolicy() & Qt::TabFocus) && !banner->icon().isNull(), qPrintable(QString(where) + " banner shows the logo and takes Tab"));
    const QSize room = banner->size() - banner->iconSize();
    expect(room.width() >= 12 && room.height() >= 12, qPrintable(QString(where) + " banner leaves room around the logo for the focus frame"));

    opened.clear();
    QTest::mouseClick(banner, Qt::LeftButton);
    expect(opened == site, qPrintable(QString(where) + " banner click opens www.httrack.com"));
    opened.clear();
    QTest::keyClick(banner, Qt::Key_Space);
    expect(opened == site, qPrintable(QString(where) + " banner opens www.httrack.com on Space"));
    opened.clear();
    QTest::mousePress(banner, Qt::LeftButton);
    QTest::mouseRelease(banner, Qt::LeftButton, Qt::NoModifier, QPoint(-10, -10));
    expect(opened.isEmpty(), qPrintable(QString(where) + " banner opens nothing when the pointer leaves it before release"));
}

// Returns @p menu's actions, with a null pointer for each separator.
static QList<QAction *> entries(QMenu *menu)
{
    QList<QAction *> list;

    for (QAction *a : menu->actions()) {
        list << (a->isSeparator() ? nullptr : a);
    }

    return list;
}

// Lists the menu bar items whose macOS role is wrong, and counts the items seen in @p seen.
static QString wrongRoles(HTTraQt *app, const QList<QAction *> &actions, int &seen)
{
    QString wrong;

    for (QAction *a : actions) {
        const QAction::MenuRole want = a == app->aboutAct ? QAction::AboutRole
                                       : a == app->aboutQtAct ? QAction::AboutQtRole
                                       : a == app->exitAct ? QAction::QuitRole
                                       : a == app->macPrefsAct ? QAction::PreferencesRole : QAction::NoRole;
        seen++;

        if (a->menuRole() != want) {
            wrong += " [" + a->text() + "]";
        }

        if (a->menu() != nullptr) {
            wrong += wrongRoles(app, a->menu()->actions(), seen);
        }
    }

    return wrong;
}

// Expects every menu bar item to have its role, and @p minSeen items at least, so an empty walk fails.
static void expectRoles(HTTraQt *app, int minSeen, const char *when)
{
    int seen = 0;
    const QString wrong = wrongRoles(app, app->menuBar()->actions(), seen);
    expect(wrong.isEmpty() && seen >= minSeen,
           QString("%1: %2 items, these have a guessed macOS role:%3").arg(when).arg(seen).arg(wrong).toUtf8().constData());
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [] {
        if (QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << m->text();
            boxParents << m->parentWidget();
            m->accept();
        } else if (QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            if (QPlainTextEdit *words = d->findChild<QPlainTextEdit *>("wordList")) {
                boxes << d->findChild<QLabel *>("wordsAbove")->text() + "\n" + words->toPlainText() + "\n" + d->findChild<QLabel *>("wordsBelow")->text();
                boxParents << d->parentWidget();
                d->accept();
            }
        }
    });
    answer.start(50);

    // The keys stay when a catalog moves or drops the text after the tab.
    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly), "write the catalog");
    catalog.write("LANGUAGE_NAME\nTest\nNew project\\tCtrl+N\nNouveau\\tCtrl+M\n&Open...\\tCtrl+O\n&Ouvrir...\nReady\nPret\n&Delete...\n&Supprimer\nView log\nVoir le journal...\n");
    catalog.close();
    cTranslator tr;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->urlOpener = fakeOpener;
    // The constructor loads the locale's catalog, so ours goes in after it.
    expect(tr.loadTranslation(catalog.fileName()), "load the catalog");
    app->translateActions();
    expect(app->newProjAct->text() == "&Nouveau" && app->newProjAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_N),
           "New project keeps Ctrl+N");
    expect(app->openProjAct->text() == QString("&Ouvrir") + QChar(0x2026) && app->openProjAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_O),
           "Open keeps Ctrl+O");
    // The English text decides the ellipsis, whatever dots the translation has.
    expect(app->delProjAct->text() == QString("&Supprimer") + QChar(0x2026) && app->viewLogAct->text().remove('&') == "Voir le journal",
           "a translation gets the English item's ellipsis");

    // A cleared status tip gives back WinHTTrack's "Ready", in the user's language.
    QStatusTipEvent tip("a tip");
    QApplication::sendEvent(app, &tip);
    expect(app->statusBar()->currentMessage() == "a tip", "the status bar shows a status tip");
    QStatusTipEvent noTip(QString{});
    QApplication::sendEvent(app, &noTip);
    expect(app->statusBar()->currentMessage() == "Pret", "the status bar says Ready once the tip is gone");
    tr.loadTranslation(dir.filePath("none.txt"));
    app->translateActions();

#ifdef Q_OS_WIN
    const QString quitItem = "E&xit", quitText = "Exit";
#else
    const QString quitItem = "&Quit", quitText = "Quit";
#endif
    expect(app->menuFile->title() == "&File" && app->menuHelp->title() == "&Help" && app->exitAct->text() == quitItem,
           "the English menus have WinHTTrack's Alt letters");
    QAction *trayQuit = app->findChild<QAction *>("trayExitAct");
    expect(trayQuit && noAlt(trayQuit->text()) == quitText, "the tray says Exit on Windows and Quit elsewhere");

    expect(app->pauseOptAct->text() == "&Pause transfer" && app->contentAct->text() == "C&ontents"
           && app->loadDefOptAct->text() == QString("&Load default options") + QChar(0x2026), "the items WinHTTrack's letters miss get the first free letter");

    // Only the items that open a dialog end with "…", never with three dots.
    for (QAction *a : {app->openProjAct, app->delProjAct, app->loadDefOptAct, app->saveOptAct, app->resetOptToDefAct,
                       app->loadOptAct, app->saveOptAsAct, app->macPrefsAct}) {
        expect(a->text().endsWith(QChar(0x2026)) && !a->text().contains(".."), qPrintable("a dialog item ends with one ellipsis: " + a->text()));
    }

    for (QAction *a : {app->browseAct, app->checkAct, app->stepByStepAct, app->contentAct, app->reportBugAct, app->suggestAct, app->aboutAct}) {
        expect(!a->text().endsWith('.') && !a->text().endsWith(QChar(0x2026)), qPrintable("an item that asks nothing has no ellipsis: " + a->text()));
    }

    QString submenu;

    for (QAction *a : app->menuPreferences->actions()) {
        submenu += a->menu() != nullptr ? a->text() : QString();
    }

    expect(submenu.remove('&') == "Language preference", "the Language submenu has no ellipsis");

    for (QAction *a : app->findChildren<QAction *>()) {
        expect(!a->statusTip().endsWith('.') && !a->statusTip().endsWith(QChar(0x2026)), qPrintable("a status tip has no ellipsis: " + a->statusTip()));
    }

    expect(cTranslator::withEllipsis("Options..") == QString("Options") + QChar(0x2026)
           && cTranslator::withoutEllipsis(QString("Contents ") + QChar(0x2026) + " ") == "Contents", "a translation's own dots are replaced");

#ifndef Q_OS_WIN
    expect(app->exitAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_Q), "Exit has Ctrl+Q");
#endif

    // WinHTTrack greys the Mirror and Log titles unless a mirror runs.
    app->activatePage(0);
    expect(!app->menuMirror->isEnabled() && !app->menuLog->isEnabled(), "the start page greys Mirror and Log");
    expect(preferencesItemsAre(app, true), "the start page enables Preferences");
    app->pauseOptAct->setEnabled(true);
    app->viewLogAct->setEnabled(true);
    expect(app->menuMirror->isEnabled() && app->menuLog->isEnabled(), "an enabled item enables its menu");
    QList<bool> windowItems;

    for (QAction *a : app->menuWindow->actions()) {
        windowItems << a->isEnabled();
        a->setEnabled(false);
    }

    expect(!app->menuWindow->isEnabled(), "a Window menu with no usable item is grey");
    app->hideAct->setEnabled(true);
    expect(app->menuWindow->isEnabled(), "Hide enables the Window menu");

    for (int i = 0; i < windowItems.size(); i++) {
        app->menuWindow->actions()[i]->setEnabled(windowItems[i]);
    }

    app->activatePage(5);
    expect(!app->menuMirror->isEnabled() && !app->menuLog->isEnabled(), "the end page greys Mirror and Log");
    expect(preferencesItemsAre(app, false) && app->endNoticeAct->isEnabled(), "the end page greys Preferences but its end notice");

    for (int page : {0, 1, 2}) {
        app->activatePage(5);
        app->activatePage(page);
        expect(preferencesItemsAre(app, true), QString("page %1 enables Preferences again after the end page").arg(page).toUtf8().constData());
    }

    // Each page sets every item, whatever the page before it left. The progress page is checked in wizardtest.h.
    for (int page : {0, 1, 2, 3, 5}) {
        app->activatePage(5);

        for (QAction *a : {app->viewLogAct, app->viewErrLogAct, app->pauseOptAct, app->viewTransferAct, app->modifyOptAct}) {
            a->setEnabled(page != 5);
        }

        for (QAction *a : app->menuPreferences->actions()) {
            a->setEnabled(page == 5 && a != app->endNoticeAct);
        }

        app->macPrefsAct->setEnabled(page == 5);
        app->activatePage(page);
        const QString wrong = wrongMenuItems(app, page);
        expect(wrong.isEmpty(), QString("page %1 sets these items wrong:%2").arg(page).arg(wrong).toUtf8().constData());
    }

    app->activatePage(0);

    // WinHTTrack.rc's order, plus HTTraQt's end-of-mirror notice and Language menu.
    QList<QAction *> prefs = entries(app->menuPreferences);
#ifdef Q_OS_MACOS
    expect(prefs.removeAll(app->macPrefsAct) == 1, "the macOS Preferences menu holds the Preferences item");
#endif
    expect(prefs.size() == 9 && prefs.last() && prefs.last()->menu(), "Preferences ends with the Language menu");
    prefs.removeLast();
    expect(prefs == QList<QAction *>() << app->loadDefOptAct << app->saveOptAct << app->resetOptToDefAct << nullptr
           << app->loadOptAct << app->saveOptAsAct << nullptr << app->endNoticeAct, "Preferences has WinHTTrack's order");
    expect(entries(app->menuMirror) == QList<QAction *>() << app->modifyOptAct << nullptr << app->pauseOptAct,
           "Mirror has WinHTTrack's order");
    expect(entries(app->menuLog) == QList<QAction *>() << app->viewLogAct << app->viewErrLogAct << nullptr << app->viewTransferAct,
           "Log has WinHTTrack's order");
    expect(app->checkAct->text() == "&Check program updates" && app->checkAct->statusTip() == "Check program updates",
           "the Help item that opens the update check says so");
    expect(entries(app->menuHelp) == QList<QAction *>() << app->checkAct << app->contentAct << app->stepByStepAct << app->reportBugAct
           << app->suggestAct << nullptr << app->aboutAct << app->aboutQtAct, "Report a bug and Suggest an improvement sit after Step by step");
    expect(noAlt(app->reportBugAct->text()) == "Report a bug" && app->reportBugAct->text().contains('&') && app->reportBugAct->statusTip() == "Report a bug",
           qPrintable("Report a bug has a catalog text, an Alt letter and a status tip: " + app->reportBugAct->text()));
    opened.clear();
    app->reportBugAct->trigger();
    expect(opened == QList<QUrl> {bugReportUrl()}, "Report a bug opens the prefilled bug form");
    expect(noAlt(app->suggestAct->text()) == "Suggest an improvement" && app->suggestAct->text().contains('&')
           && app->suggestAct->statusTip() == "Suggest an improvement",
           qPrintable("Suggest an improvement has a catalog text, an Alt letter and a status tip: " + app->suggestAct->text()));
    opened.clear();
    app->suggestAct->trigger();
    expect(opened == QList<QUrl> {QUrl("https://github.com/xroche/httraqt/issues/new?template=feature.yml")},
           "Suggest an improvement opens the feature form");
    QList<QAction *> file = entries(app->menuFile);
    const qsizetype del = file.indexOf(app->delProjAct);
    expect(del >= 0 && file.value(del + 1) == nullptr && file.value(del + 2) == app->browseAct, "a separator sits between Delete and Browse sites");

    // Qt on macOS moves an item to the app menu when its text looks like About, Preferences or Quit, even translated.
    expectRoles(app, 30, "at start");
    expect(app->macPrefsAct->menuRole() == QAction::PreferencesRole, "Language is macOS's Preferences");
#ifdef Q_OS_MACOS
    expect(app->macPrefsAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_Comma), "the Preferences item has Cmd+,");
#else
    expect(app->macPrefsAct->associatedObjects().isEmpty(), "the Preferences item stays out of the menus outside macOS");
#endif
    const QMenu *tray = app->findChild<QMenu *>("trayIconMenu");
    const QList<QAction *> trayItems = tray != nullptr ? tray->actions() : QList<QAction *>();
    expect(trayItems.size() >= 3 && std::all_of(trayItems.begin(), trayItems.end(), [](const QAction *a) { return a->menuRole() == QAction::NoRole; }),
           "no tray menu item has a macOS role");
    QTemporaryFile whtt(dir.filePath("XXXXXX.whtt"));
    expect(whtt.open(), "create a recent project");
    int roleChanges = 0;

    for (QAction *a : {app->aboutAct, app->aboutQtAct, app->exitAct}) {
        QObject::connect(a, &QAction::changed, app, [&roleChanges] { ++roleChanges; });
    }

    app->addToRecent(whtt.fileName());
    expect(roleChanges == 0, "a recent-menu rebuild leaves About, About Qt and Exit untouched");
    QMenu *recent = nullptr;

    for (QAction *a : app->menuFile->actions()) {
        recent = a->menu() != nullptr ? a->menu() : recent;
    }

    expect(recent != nullptr && !recent->actions().isEmpty(), "File lists the recent project");
    expectRoles(app, 31, "after a recent project is added");

    // The banners open www.httrack.com.
    StartTab *start = static_cast<StartTab *>(app->widgets[0]);
    expect(start->l_version->text().contains(HTTQTVERSION_FULL), "the Start page shows the full version");
    QToolButton *welcome = start->bannerButton;
    checkBanner(welcome, "welcome");
    opened.clear();
    welcome->setFocus();
    QTest::keyClick(welcome, Qt::Key_Return);
    expect(opened == QList<QUrl>{QUrl("https://www.httrack.com")} && app->currentTab == 0, "Enter on the welcome banner opens the site, not the next page");
    AboutDialog *about = new AboutDialog(app);
    checkBanner(about->bannerButton, "About");
    about->show();
    expect(QTest::qWaitForWindowExposed(about), "About shows");
    about->bannerButton->setFocus();
    opened.clear();
    QTest::keyClick(about->bannerButton, Qt::Key_Return);
    expect(opened == QList<QUrl>{QUrl("https://www.httrack.com")} && about->isVisible(), "Enter on the About banner opens the site and keeps About open");
    QKeyEvent held(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QString(), /*autorep=*/true);
    QApplication::sendEvent(about->bannerButton, &held);
    expect(opened.size() == 1 && about->isVisible(), "holding Enter on the About banner opens the site once and keeps About open");
    expect(about->label->text().contains("Engine and interfaces: Xavier Roche<br>")
           && about->label->text().contains("<br>Qt interface: Eduard Kalinowski and Xavier Roche"), "About credits the Qt interface");
    expect(about->label->text().startsWith(QString("HTTraQt Website Copier v.") + HTTQTVERSION_FULL + "<br>"), "About names the program without Qt4/Qt5");
    expect(about->label->text().contains("<a href=\"https://www.httrack.com\">"), "About links to the https site");
    expect(about->label_3->text().endsWith("- Donate<br>- Make or correct translation"), "About lists Donate and translation apart");
    opened.clear();
    emit about->label_3->linkActivated(about->label_3->text());
    expect(opened == QList<QUrl> {bugReportUrl()} && about->label_3->text().contains(">" + cTranslator::translate(_REPORT_BUG) + "</a>"),
           qPrintable("the About bug line opens the prefilled bug form: " + about->label_3->text()));
    expect(about->label_3->text().contains("href=\"https://github.com/xroche/httraqt/issues/new\""), "the About bug link points to the bug form");
    browserWorks = false;
    boxParents.clear();
    emit about->label_3->linkActivated(about->label_3->text());
    browserWorks = true;
    expect(boxParents == QList<QWidget *> {about}, "the no-browser warning opens over About, not behind it");
    delete about;

    // WinHTTrack's texts, from catalog keys.
    expect(static_cast<OptionsTab *>(app->widgets[2])->label05->text() == "&URL list (.txt):", "the URL list label has no file filter");
    OptionsDialog *options = new OptionsDialog(app);
    expect(options->buttonOk->text() == "&OK", "the options dialog says OK");
    delete options;
    InsertUrlDialog *addUrl = new InsertUrlDialog(app);
    expect(noAlt(addUrl->label1226->text()) == "Login:" && noAlt(addUrl->label1227->text()) == "Password:" && noAlt(addUrl->label1->text()) == "OK",
           "the Add URL dialog says Login:, Password: and OK");
    delete addUrl;
    app->currentTab = 4;
    app->buttonsWidget->onButtons(4);
    expect(app->buttonsWidget->stopButton->text() == "Stop", "the progress page says Stop");
    app->currentTab = 0;
    app->buttonsWidget->onButtons(0);
    expect(app->buttonsWidget->stopButton->text() == quitText, "the start page says Exit on Windows and Quit elsewhere");

    // Say so when no browser opens.
    browserWorks = false;
    boxes.clear();
    QMetaObject::invokeMethod(app, "contens");
    QMetaObject::invokeMethod(app, "stepByStep");
    app->buttonsWidget->onHelp();
    expect(boxes == QStringList() << "Unable to find Help files!" << "Unable to find Help files!" << "Unable to find Help files!",
           "help says that it found no help");
    boxes.clear();
    opened.clear();
    QMetaObject::invokeMethod(app, "checkUpdates");
    expect(boxes.size() == 1 && opened.size() == 1 && boxes[0] == "Cannot open a web browser for\n" + opened[0].toDisplayString() + "\n",
           "the update check says that no browser opened");
    browserWorks = true;
    boxes.clear();
    QMetaObject::invokeMethod(app, "contens");
    QMetaObject::invokeMethod(app, "checkUpdates");
    expect(boxes.isEmpty(), "no message when the browser opens");

    // File > Browse sites says so when no browser opens.
    browserWorks = false;
    boxes.clear();
    opened.clear();
    QMetaObject::invokeMethod(app, "browseSites");
    expect(boxes.size() == 1 && opened.size() == 1 && boxes[0] == "Cannot open a web browser for\n" + QDir::toNativeSeparators(opened[0].toLocalFile()) + "\n",
           "Browse sites says that no browser opened");
    browserWorks = true;

    // A right-click on the window opens no menu, because it has no toolbar or dock.
    bool popup = false;
    QObject scope; // cancels the timer before popup goes away
    QTimer::singleShot(0, &scope, [&popup] {
        if (QWidget *p = QApplication::activePopupWidget()) {
            popup = true;
            p->close();
        }
    });
    QContextMenuEvent right(QContextMenuEvent::Mouse, QPoint(5, 5), app->mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(app, &right);
    QCoreApplication::processEvents();
    expect(!popup, "a right-click on the window opens no menu");

#ifdef Q_OS_MACOS
    expect(entries(app->menuWindow).mid(0, 6) == QList<QAction *>() << app->minimizeAct << app->zoomAct << nullptr << app->treeAct << nullptr << app->hideAct,
           "the Window menu starts with Minimize and Zoom");
    expect(app->minimizeAct->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_M) && app->modifyOptAct->shortcut().isEmpty(),
           "Cmd+M minimizes, and Modify options leaves it free");
#else
    expect(app->minimizeAct->associatedObjects().isEmpty() && app->zoomAct->associatedObjects().isEmpty(),
           "Minimize and Zoom stay out of the menus outside macOS");
    expect(entries(app->menuWindow).mid(0, 3) == QList<QAction *>() << app->treeAct << nullptr << app->hideAct,
           "the Window menu starts with Show project tree");
#endif
    QTemporaryDir qm;
    QTranslator minimizeQm, zoomQm;
    const auto install = [&qm](QTranslator &t, const QByteArray &ctx, const QByteArray &source) {
        const QString path = qm.filePath(QString::fromLatin1(source) + ".qm");
        return qmwriter::write(path, source, "qt-" + QString::fromLatin1(source), ctx) && t.load(path) && QCoreApplication::installTranslator(&t);
    };
    expect(install(minimizeQm, "QMdiSubWindow", "Minimize") && install(zoomQm, "QShortcut", "Zoom"), "install Qt catalogs for Minimize and Zoom");
    app->translateActions();
    expect(app->minimizeAct->text().remove('&') == "qt-Minimize" && app->zoomAct->text().remove('&') == "qt-Zoom",
           "Minimize and Zoom take Qt's translations");
    QCoreApplication::removeTranslator(&minimizeQm);
    QCoreApplication::removeTranslator(&zoomQm);
    const auto state = [app](QAction *act) {
        act->trigger();
        QCoreApplication::processEvents();
        return app->windowState();
    };
    app->showNormal();
    QCoreApplication::processEvents();
    expect(state(app->zoomAct) == Qt::WindowMaximized, "Zoom maximizes the window");
    expect(state(app->zoomAct) == Qt::WindowNoState, "Zoom again restores it");
    expect(state(app->minimizeAct) & Qt::WindowMinimized, "Minimize minimizes the window");
    app->showNormal();

    const QAction *help = app->findChild<QAction *>("stepHelpAct");
    const QList<QKeySequence> helpKeys = help != nullptr ? help->shortcuts() : QList<QKeySequence>();
#ifdef Q_OS_MACOS
    expect(helpKeys == QList<QKeySequence>() << QKeySequence(Qt::Key_F1) << QKeySequence(Qt::CTRL | Qt::Key_Question),
           "help opens with F1 and Cmd+?");
#else
    expect(helpKeys == QList<QKeySequence>() << QKeySequence(Qt::Key_F1), "help opens with F1");
#endif

    // Last, because it loads the checked language's catalog.
    app->suggestAct->setText("stale");
    expect(QMetaObject::invokeMethod(app, "setLang", Q_ARG(QAction *, nullptr)), "switch the language");
    expect(noAlt(app->suggestAct->text()) == cTranslator::translate(_SUGGEST_IMPROVEMENT), "a language switch translates Suggest an improvement");
    expectRoles(app, 31, "after a language switch");

    delete app;

    if (failures == 0) {
        std::printf("menus: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
