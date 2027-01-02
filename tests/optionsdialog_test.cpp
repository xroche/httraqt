// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cstdio>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QStandardPaths>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QGroupBox>
#include <QImage>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLocale>
#include <QMap>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QFileInfo>
#include <QLabel>
#include <QSettings>
#include <QTimer>
#include <QToolButton>
#include <QTemporaryDir>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextBrowser>
#include <QScreen>
#include <QFileDialog>
#include <QFormLayout>
#include <QListWidget>
#include <QStackedWidget>
#include <QTabBar>
#include <QDialogButtonBox>
#include <QSignalSpy>
#include <QTest>
#include <QTextCursor>
#include <QTextEdit>
#include <QTreeView>
#include <QAbstractItemView>
#include <QUrl>
#include <QValidator>
#include "httraqt.h"
#include "tabstop.h"
#include "usersettings.h"
#include "OptionsDialog.h"
#include "AcceptDialog.h"
#include "BuildStringDialog.h"
#include "AboutDialog.h"
#include "InsertUrlDialog.h"
#include "NewProjTab.h"
#include "buttonPanel.h"
#include "OptionsTab.h"
#include "projectfiles.h"
#include "resourcedirs.h"
#include "systemproxy.h"
#include "altletter.h"

static int failures = 0;

static void expect(bool ok, const QString &what, const QString &detail = QString())
{
    if (!ok) {
        std::printf("FAIL: %s: %s\n", qPrintable(what), qPrintable(detail));
        failures++;
    }
}

// Does opening the dialog and pressing OK keep the saved browser and agent?
static void roundTrip(HTTraQt *app, const QString &name, const QString &agent)
{
    app->initOptions();
    cOptions::prOptions["BrowserName"] = name;
    cOptions::prOptions["BrowserID"] = agent;

    OptionsDialog dialog(app);
    dialog.getFromGUI();

    const QString what = name + " / " + agent;
    expect(cOptions::prOptions["BrowserName"].toString() == name, what, "BrowserName " + cOptions::prOptions["BrowserName"].toString());
    expect(cOptions::prOptions["BrowserID"].toString() == agent, what, "BrowserID " + cOptions::prOptions["BrowserID"].toString());
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
static const QPointF dragAt(1, 1); // Newer Qt deprecates the QPoint constructor.
static QPointF dragPos(const QPointF &at)
{
    return at;
}
#else
static const QPoint dragAt(1, 1);
static QPoint dragPos(const QPointF &at)
{
    return at.toPoint();
}
#endif

// Does a project dropped on the project page fill its base path and name?
static void dropOnProjectPage(HTTraQt *app)
{
    QTemporaryDir base;
    QDir().mkpath(base.path() + "/dropped/hts-cache");
    NewProjTab *tab = app->findChild<NewProjTab *>();
    QMimeData mime;
    mime.setUrls({QUrl::fromLocalFile(base.path() + "/dropped")});
    QDragEnterEvent enter(dragAt, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tab, &enter);
    QDropEvent drop(QPointF(1, 1), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tab, &drop);

    const QString path = tab->findChild<QLineEdit *>("editBasePath")->text();
    const QString name = tab->findChild<QComboBox *>("comboProjName")->currentText();
    expect(enter.isAccepted() && drop.isAccepted() && path == base.path() && name == "dropped", "dropped project", path + " " + name);
}

// Does a drop on a label of the URL page add the URLs, as one on the URL box does?
static void dropOnUrlPage(HTTraQt *app)
{
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);
    tab->textEdit->setPlainText("http://kept.test/");
    QWidget *target = tab->label02;

    while (target != nullptr && !target->acceptDrops()) { // as the window picks the drop target
        target = target->parentWidget();
    }

    const QList<QMimeData *> drops = {new QMimeData, new QMimeData};
    drops[0]->setUrls({QUrl("http://link.test/")});
    drops[1]->setText("http://text.test/");

    for (QMimeData *mime : drops) {
        QDragEnterEvent enter(dragAt, Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
        QDropEvent drop(QPointF(1, 1), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);

        if (target == tab) {
            QCoreApplication::sendEvent(target, &enter);
            QCoreApplication::sendEvent(target, &drop);
        }

        expect(enter.isAccepted() && drop.isAccepted(), "a drop on the URL page is taken", mime->text());
        delete mime;
    }

    const QString text = tab->textEdit->toPlainText();
    expect(text == "http://kept.test/\nhttp://link.test/\nhttp://text.test/\n", "dropped URLs are added", text);
    tab->textEdit->clear();
}

// As in WinHTTrack, a start shows no project name.
static void emptyNameAtStart(HTTraQt *app)
{
    NewProjTab *tab = static_cast<NewProjTab *>(app->widgets[1]);
    app->activatePage(1);
    expect(app->currentProject.isEmpty() && tab->comboProjName->currentText().isEmpty(), "a start shows no project name",
           app->currentProject + " " + tab->comboProjName->currentText());
    expect(tab->comboProjName->findText("foo") >= 0, "a start lists the existing projects");
    app->activatePage(0);
}

// Does opening the project fill its name, and is it not saved as the last project?
static void openFillsName(HTTraQt *app, const QString &base)
{
    NewProjTab *tab = static_cast<NewProjTab *>(app->widgets[1]);
    app->restartWizard(); // earlier checks left a project in this window
    expect(app->openProjectPath(base + "/foo") && app->currentProject == "foo" && tab->comboProjName->currentText() == "foo",
           "opening a project fills its name", app->currentProject + " " + tab->comboProjName->currentText());
    userSettings().remove("LASTPROJ");
    app->writeGUISettings();
    expect(!userSettings().contains("LASTPROJ"), "the last project is not saved");
}

// Does a project named on the command line open at the options page, and is its .whtt saved beside it?
static void openFromPath(HTTraQt *app)
{
    QTemporaryDir base;
    const QString dir = base.path() + "/site";
    QDir().mkpath(dir + "/hts-cache");

    if (!projectFromPath(dir)) {
        expect(false, "project path", dir);
        return;
    }

    app->restartWizard(); // earlier checks left a project in this window
    expect(app->openProjectPath(dir), "open project", dir);
    expect(app->currentTab == 2, "opened at the options page", QString::number(app->currentTab));
    expect(app->currentWorkDir == base.path() && app->currentProject == "site", "project kept",
           app->currentWorkDir + " " + app->currentProject);

    app->rememberProject();
    const QString whtt = QDir::cleanPath(base.path() + "/site.whtt");
    expect(QFileInfo::exists(whtt), ".whtt beside the project folder", whtt);
    const QStringList recent = userSettings().value("RecentProjects").toStringList();
    expect(!recent.isEmpty() && recent.first() == whtt, "first recent project", recent.join(" "));
}

static bool writeText(const QString &path, const QByteArray &text = {})
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(text) == text.size();
}

static QList<QStringList> started; // the windows New and Open started

static bool fakeStart(const QStringList &args)
{
    started << args;
    return true;
}

// Sends a drag and a drop of @p paths at @p widget's centre, then returns the text of the box it showed, if any.
// A null @p target picks the drop target as the window does.
static QString dropFiles(HTTraQt *app, QWidget *widget, const QStringList &paths, bool *taken, QWidget *target = nullptr)
{
    QMimeData mime;
    QList<QUrl> urls;

    for (const QString &path : paths) {
        urls << (path.contains("://") ? QUrl(path) : QUrl::fromLocalFile(path));
    }

    mime.setUrls(urls);

    if (target == nullptr) {
        target = widget;
    }

    while (!target->acceptDrops() && target != app) { // as the window picks the drop target
        target = target->parentWidget();
    }

    const QPointF at = widget->mapTo(target, widget->rect().center());
    QDragEnterEvent enter(dragPos(at), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target, &enter);
    QDropEvent drop(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);

    if (enter.isAccepted()) {
        QApplication::sendEvent(target, &drop);
    }

    *taken = enter.isAccepted() && drop.isAccepted();
    QString shown;
    // The context cancels the timer when this function returns, so it never writes a dead `shown`.
    QObject scope;
    QTimer::singleShot(100, &scope, [&shown]() {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            shown = box->text();
            box->accept();
        }
    });
    QTest::qWait(300);
    return shown;
}

static bool makeProject(const QString &base, const QString &name)
{
    return QDir().mkpath(base + "/" + name + "/hts-cache") && writeText(base + "/" + name + ".whtt");
}

// Does a file dropped on the window open as a project, as WinHTTrack's main frame does?
static void dropOnWindow(HTTraQt *app)
{
    QTemporaryDir base;
    const QString b = base.path();
    expect(makeProject(b, "one") && makeProject(b, "two") && writeText(b + "/notes.txt"), "drop projects made");
    app->show();
    expect(app->acceptDrops(), "the main window takes drops");
    bool taken = false;

    app->restartWizard();
    QString shown = dropFiles(app, app->widgets[0], {b + "/one.whtt"}, &taken);
    expect(taken && shown.isEmpty() && app->currentTab == 2 && app->currentProject == "one" && started.isEmpty(), "a .whtt dropped on the welcome page opens",
           QString::number(app->currentTab) + " " + app->currentProject + " " + shown);
    const QStringList recent = userSettings().value("RecentProjects").toStringList();
    expect(!recent.isEmpty() && recent.first() == QDir::cleanPath(b + "/one.whtt"), "a dropped project is listed first", recent.join(" "));

    app->restartWizard();
    shown = dropFiles(app, app->widgets[0], {b + "/one.whtt", b + "/two.whtt"}, &taken);
    expect(taken && app->currentProject == "one" && started == QList<QStringList>({{b + "/two.whtt"}}), "two drops open the second in a new window",
           app->currentProject + " " + QString::number(started.size()));
    started.clear();

    app->restartWizard();
    shown = dropFiles(app, app->widgets[0], {b + "/two"}, &taken);
    expect(taken && app->currentTab == 2 && app->currentProject == "two", "a dropped project folder opens", app->currentProject);

    app->restartWizard();
    shown = dropFiles(app, app->widgets[0], {b + "/notes.txt"}, &taken);
    expect(taken && shown.startsWith(cTranslator::translate(_FILENOTFOUND)) && app->currentTab == 0 && started.isEmpty(), "a dropped .txt says File not found",
           shown + " " + QString::number(app->currentTab));

    shown = dropFiles(app, app->widgets[0], {"https://example.com/one.whtt"}, &taken);
    expect(!taken && app->currentTab == 0, "a dropped web address is refused");

    // The URL page keeps its own drops, as in WinHTTrack.
    app->activatePage(2);
    OptionsTab *urls = static_cast<OptionsTab *>(app->widgets[2]);
    urls->textEdit->clear();
    const QString before = app->currentProject;
    shown = dropFiles(app, urls->textEdit->viewport(), {b + "/one.whtt"}, &taken);
    expect(taken && urls->textEdit->toPlainText().contains("one.whtt") && app->currentProject == before && app->currentTab == 2 && started.isEmpty(),
           "a .whtt dropped on the URL box is added as a URL", urls->textEdit->toPlainText() + " " + app->currentProject);
    urls->textEdit->clear();
    shown = dropFiles(app, urls->label02, {b + "/one.whtt"}, &taken, app);
    expect(!taken && app->currentProject == before && app->currentTab == 2 && started.isEmpty(), "the window refuses a drop on the URL page",
           app->currentProject + " " + QString::number(started.size()));
    app->restartWizard();

    // During a mirror, the progress page keeps drops for its URLs and the tree opens a new window.
    app->currentTab = 4;
    app->widgets[0]->hide();
    app->widgets[4]->show();
    shown = dropFiles(app, app->widgets[4], {b + "/one.whtt"}, &taken);
    expect(!taken && started.isEmpty(), "a .whtt dropped on the progress page is refused");
    app->projectChosen = true;
    shown = dropFiles(app, app->findChild<QTreeView *>("dirView"), {b + "/one.whtt"}, &taken);
    expect(taken && started == QList<QStringList>({{b + "/one.whtt"}}), "a .whtt dropped on the tree during a mirror opens a new window",
           QString::number(started.size()));
    started.clear();
    app->widgets[4]->hide();
    app->restartWizard();
    app->hide();
}

// Do New and Open start a new window once Back left the project page with a name, as in WinHTTrack?
static void typedNameHeld(HTTraQt *app)
{
    QTemporaryDir base;
    const QString b = base.path();
    expect(makeProject(b, "other"), "typed-name project made");
    QAction *newAct = app->findChild<QAction *>("newProjAct");
    QComboBox *name = app->widgets[1]->findChild<QComboBox *>("comboProjName");

    app->restartWizard();
    app->activatePage(1);
    app->widgets[1]->findChild<QLineEdit *>("editBasePath")->setText(b);
    name->setEditText("typed");
    newAct->trigger();
    expect(started.isEmpty() && app->currentTab == 0, "New on the project page still reuses the window");

    app->activatePage(1);
    name->setEditText("typed");
    app->buttonsWidget->onBack();
    newAct->trigger();
    expect(started == QList<QStringList>({{}}), "New after Back with a typed name starts a new window", QString::number(started.size()));
    started.clear();

    expect(app->openProjectPath(b + "/other.whtt") && started == QList<QStringList>({{b + "/other.whtt"}}) && app->currentTab == 0,
           "Open after Back with a typed name starts a new window", QString::number(started.size()));
    started.clear();

    app->activatePage(1);
    name->setEditText("");
    app->buttonsWidget->onBack();
    newAct->trigger();
    expect(started.isEmpty(), "New after Back with no name reuses the window");
    app->restartWizard();
}

// As the file URL handler, a QTextBrowser records what the desktop would open.
static bool opens(const QTextBrowser &desktop, const QString &path)
{
    return desktop.source() == QUrl::fromLocalFile(path);
}

// Does activating a tree item open a .whtt as a project, add it to the recent projects, and open other files on the desktop?
static void treeActivate(HTTraQt *app)
{
    QTemporaryDir base;
    const QString notes = base.path() + "/notes.txt";
    const QString whtt = base.path() + "/site.WHTT";
    const QString recentWhtt = QDir::cleanPath(base.path() + "/site.whtt"); // the name the open saves
    expect(QDir().mkpath(base.path() + "/site/hts-cache") && writeText(notes) && writeText(whtt) && writeText(recentWhtt),
           "tree files", base.path());

    QTextBrowser desktop;
    QDesktopServices::setUrlHandler("file", &desktop, "setSource");
    app->activatePage(0); // the start page
    QTimer noModal; // a wrongly opened file shows a modal box, which would hang the test
    QObject::connect(&noModal, &QTimer::timeout, &noModal, [] {
        if (QDialog *box = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            expect(false, "no modal box from a double-click", box->windowTitle());
            box->done(0);
        }
    });
    noModal.start(100);

    emit app->dirView->activated(app->dModel.index(base.path() + "/site"));
    expect(desktop.source().isEmpty() && app->currentTab == 0, "a folder opens nothing", desktop.source().toString());

    emit app->dirView->activated(app->dModel.index(notes));
    expect(opens(desktop, notes), "a file opens on the desktop", desktop.source().toString());

    QStringList seeded; // five entries, so the cap of 4 shows; the project sits second, so a duplicate shows
    for (const char *name : {"a", "site", "b", "c", "d"}) {
        seeded << QDir::cleanPath(base.path() + "/" + name + ".whtt");
        expect(writeText(seeded.last()), "recent file", seeded.last());
    }
    userSettings().setValue("RecentProjects", seeded);
    emit app->dirView->activated(app->dModel.index(whtt));
    expect(app->currentTab == 2 && app->currentProject == "site", "a .WHTT opens its project",
           QString::number(app->currentTab) + " " + app->currentProject);
    expect(opens(desktop, notes), "a .whtt is not sent to the desktop", desktop.source().toString());
    const QStringList recent = userSettings().value("RecentProjects").toStringList();
    expect(recent == QStringList({recentWhtt, seeded[0], seeded[2], seeded[3]}),
           "a project opened from the tree goes first in the recent projects, once, in a list of 4", recent.join(" "));

    // WinHTTrack says "Cannot open" when no program opens the file.
    noModal.stop();
    QStringList shown;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [&shown] {
        QDialog *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (QPlainTextEdit *words = box ? box->findChild<QPlainTextEdit *>("wordList") : nullptr) {
            shown << box->findChild<QLabel *>("wordsAbove")->text() + "\n" + words->toPlainText() + "\n" + box->findChild<QLabel *>("wordsBelow")->text();
            box->accept();
        } else if (box) {
            shown << QStringLiteral("unexpected %1").arg(QLatin1String(box->metaObject()->className())); // fails at once rather than hangs
            box->reject();
        }
    });
    answer.start(50);
    app->urlOpener = [](const QUrl &) {
        return false;
    };
    emit app->dirView->activated(app->dModel.index(notes));
    app->urlOpener = QDesktopServices::openUrl;
    expect(shown == QStringList("Cannot open a web browser for\n" + QDir::toNativeSeparators(notes) + "\n"),
           "a file that does not open says so", shown.join(" "));

    QDesktopServices::unsetUrlHandler("file");
}

// Does Browse after a mirror open the base folder's index, or the folder when it has none, as WinHTTrack does?
static void browseProject(HTTraQt *app)
{
    QTemporaryDir base;
    const QString site = base.path() + "/site";
    expect(QDir().mkpath(site + "/hts-cache"), "project folder", base.path());
    expect(writeText(site + "/index.html"), "project index", base.path());
    QTextBrowser desktop;
    QDesktopServices::setUrlHandler("file", &desktop, "setSource");
    app->currentWorkDir = base.path();
    app->currentProject = "site";
    for (int page : {0, 1, 2, 3, 5}) {
        if (page == 3) { // the confirm page needs an address, which page 2 reloads from the project
            app->findChild<OptionsTab *>()->textEdit->setPlainText("http://example.com/");
        }

        app->activatePage(page);
        expect(app->currentTab == page && app->browseAct->isEnabled(), QString("Browse sites is enabled on page %1, as in WinHTTrack").arg(page), QString("on page %1").arg(app->currentTab));
    }

    app->activatePage(5); // the mirror is finished

    app->browseAct->trigger();
    expect(opens(desktop, base.path()), "Browse with no top index opens the base folder", desktop.source().toString());

    expect(writeText(base.path() + "/index.html"), "top index", base.path());
    app->browseAct->trigger();
    expect(opens(desktop, base.path() + "/index.html"), "Browse opens the top index", desktop.source().toString());

    QDesktopServices::unsetUrlHandler("file");
}

// Returns the raw value of @p key in a project's winprofile.ini, or "(none)", read without the product's parser.
static QString saved(const QTemporaryDir &base, const QString &project, const QString &key = "Category")
{
    QFile f(base.path() + "/" + project + "/hts-cache/winprofile.ini");
    const QString text = f.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(f.readAll()) : QString();

    for (const QString &line : text.split('\n')) {
        if (line.startsWith(key + "=")) {
            return line.mid(key.size() + 1);
        }
    }

    return "(none)";
}

static void writeProjects(HTTraQt *app, const QString &base, const QList<QPair<QString, QString>> &projectCategories)
{
    app->currentWorkDir = base;

    for (const auto &[name, category] : projectCategories) {
        app->currentProject = name;
        app->initOptions();
        app->SetProfile("Category", category);
        app->writeSettings(false);
    }
}

// Types @p text over the contents of @p edit, as a user would.
static void type(QLineEdit *edit, const QString &text)
{
    edit->selectAll();

    for (const QChar c : text) {
        QKeyEvent key(QEvent::KeyPress, 0, Qt::NoModifier, QString(c));
        QCoreApplication::sendEvent(edit, &key);
    }
}

// Does the project page list the saved categories, show the open project's, and save only a changed one?
static void projectCategory(HTTraQt *app)
{
    QTemporaryDir base, other;
    writeProjects(app, base.path(), {{"a", "Art & Café 100%"}, {"b", "News"}, {"c", "News"}, {"nocat", ""}});
    // Hand-written, so a Next that saves nothing leaves out the Near key.
    expect(QDir().mkpath(other.path() + "/a/hts-cache") && writeText(other.path() + "/a/hts-cache/winprofile.ini", "Category=Zed\n"),
           "other/a profile", other.path());

    app->currentWorkDir = QDir::homePath(); // so typing a base path below changes the work folder
    app->activatePage(1); // the project page
    NewProjTab *tab = static_cast<NewProjTab *>(app->widgets[1]);
    QComboBox *combo = tab->comboProjCat;

    tab->editBasePath->setText(other.path());
    expect(combo->count() == 1 && combo->itemText(0) == "Zed", "only this folder's categories", QString::number(combo->count()));
    tab->editBasePath->setText(base.path());
    expect(app->currentWorkDir == base.path(), "a typed base path is the work folder", app->currentWorkDir);
    tab->editBasePath->setText("");
    tab->editBasePath->setText(base.path() + "/missing");
    expect(app->currentWorkDir == base.path(), "an empty or missing base path keeps the work folder", app->currentWorkDir);
    tab->editBasePath->setText(base.path());
    expect(combo->isEnabled() && combo->count() == 2 && combo->findText("Art & Café 100%") >= 0 && combo->findText("News") >= 0,
           "categories listed once each, and no blank one", QString::number(combo->count()));

    tab->selectProj("a");
    expect(combo->currentText() == "Art & Café 100%", "the project's category is shown", combo->currentText());

    type(combo->lineEdit(), "Travel");
    app->activatePage(2); // Next
    app->writeSettings(false); // Start, the only save
    expect(saved(base, "a") == "Travel", "a typed category is saved", saved(base, "a"));
    app->activatePage(1); // Back
    tab->selectProj("b");
    expect(combo->currentText() == "News", "another project shows its own category", combo->currentText());

    tab->selectProj("a");
    type(tab->comboProjName->lineEdit(), "b");
    expect(combo->currentText() == "News", "typing a project's name shows its category", combo->currentText());
    type(tab->comboProjName->lineEdit(), "d");
    app->activatePage(2); // Next
    app->writeSettings(false);
    expect(saved(base, "d") == "News", "a new project's shown category is saved", saved(base, "d"));
    app->activatePage(1); // Back

    tab->selectProj("a");
    tab->editBasePath->setText(other.path()); // lists other/a, while the box still shows base/a's category
    app->activatePage(2); // Next
    app->writeSettings(false);
    expect(saved(other, "a") == "Zed" && saved(other, "a", "Near") == "0" && combo->currentText() == "Zed",
           "Next keeps a category the user did not change", saved(other, "a") + " / " + combo->currentText());

    app->currentProject = "";
    app->activatePage(0); // the start page
}

// Does each typed name show that project's URL and category, or the new project label?
static void projectNameInfo(HTTraQt *app)
{
    QTemporaryDir base;
    writeProjects(app, base.path(), {{"a", "News"}, {"b", "Sport"}});
    app->currentProject = "a";
    app->initOptions();
    app->SetProfile("Category", QString("News"));
    app->SetProfile("CurrentUrl", QString("http://a.test/"));
    app->writeSettings(false);
    app->currentProject = "";
    app->activatePage(1); // the project page
    NewProjTab *tab = static_cast<NewProjTab *>(app->widgets[1]);
    tab->editBasePath->setText(base.path());
    tab->selectProj("b");
    app->SetProfile("CurrentUrl", QString()); // selecting only shows, so this still holds a's

    QLineEdit *name = tab->comboProjName->lineEdit();
    const QString projName = cTranslator::translate(_PROJNAME);
    type(name, "a");
    expect(tab->label03->text() == "http://a.test/" && tab->comboProjCat->currentText() == "News" && noAlt(tab->label01->text()) == projName,
           "a typed project name shows its URL and category", tab->label03->text());
    QString url;
    app->GetProfile("CurrentUrl", url);
    expect(app->currentProject == "b" && url.isEmpty(), "typing does not load the project's options", app->currentProject + " " + url);

    type(name, "new");
    expect(tab->label03->text() == cTranslator::translate(_NEWPROJECT) && noAlt(tab->label01->text()) == cTranslator::translate(_NEWPROJNAME),
           "a typed new name shows the new project label", tab->label03->text());
    type(name, "a.");
    expect(tab->label03->text() == "http://a.test/" && noAlt(tab->label01->text()) == projName, "\"a.\" shows project a, which Next opens",
           tab->label03->text());

    const QString markup = "<img src=\"/no/such.png\">http://c.test/";
    app->currentProject = "c";
    app->SetProfile("CurrentUrl", markup);
    app->writeSettings(false);
    app->currentProject = "b";
    type(name, "c");
    expect(tab->label03->text() == markup && tab->label03->textFormat() == Qt::PlainText, "a project's URL is shown as plain text",
           tab->label03->text());

    // On Windows an image on a share sends the NTLM hash. An image shown as rich text sets the label's height.
    const int tallPx = 400;
    const QString png = base.path() + "/tall.png";
    QImage tall(8, tallPx, QImage::Format_RGB32);
    tall.fill(Qt::red);
    expect(tall.save(png), "the test writes an image", png);
#ifdef Q_OS_WIN
    const QString image = "//localhost/" + png.left(1) + "$" + png.mid(2); // C:/x is \\localhost\C$\x
#else
    const QString image = png;
#endif
    QLabel rich("<img src=\"" + image + "\">");
    rich.setTextFormat(Qt::RichText);
    expect(rich.sizeHint().height() >= tallPx, "the test sees a rich text label load an image", image);
    const QString urlWithImages = "<img src=\"" + image + "\"><img src=\"\\\\192.0.2.1\\s\\a.png\">http://e.test/";
    app->currentProject = "e";
    app->SetProfile("CurrentUrl", urlWithImages);
    app->writeSettings(false);
    app->currentProject = "b";
    QElapsedTimer shown;
    shown.start();
    type(name, "e");
    const int height = tab->label03->sizeHint().height();
    expect(tab->label03->text() == urlWithImages && height < tallPx && shown.elapsed() < 3000, "a project's URL loads no image",
           QString("%1 px, %2 ms").arg(height).arg(shown.elapsed()));

    name->selectAll();
    QKeyEvent erase(QEvent::KeyPress, Qt::Key_Backspace, Qt::NoModifier);
    QCoreApplication::sendEvent(name, &erase);
    expect(name->text().isEmpty() && tab->label03->text() == cTranslator::translate(_TYPENEWPROJ) && noAlt(tab->label01->text()) == projName,
           "an emptied name asks for one", tab->label03->text());

    app->activatePage(0); // the start page
}

// Does a typed project name stay one folder inside the base path?
static void projectNameCleaned(HTTraQt *app)
{
    QTemporaryDir base;
    app->currentWorkDir = QDir::homePath();
    app->activatePage(1); // the project page
    NewProjTab *tab = static_cast<NewProjTab *>(app->widgets[1]);
    tab->editBasePath->setText(base.path() + "/in");

    QLineEdit *name = tab->comboProjName->lineEdit();
    type(name, "ab");
    name->setCursorPosition(1);
    QKeyEvent slash(QEvent::KeyPress, 0, Qt::NoModifier, "/");
    QCoreApplication::sendEvent(name, &slash);
    expect(name->text() == "a_b" && name->cursorPosition() == 2, "typing cleans the name and keeps the cursor", name->text());

    tab->comboProjName->setEditText(" ../out "); // a name set without typing
    app->activatePage(2); // Next
    expect(QDir(base.path() + "/in/.._out/hts-cache").exists(), "Next uses the cleaned name");
    expect(app->currentProject == ".._out" && name->text() == ".._out", "the page shows the name used", app->currentProject);
    expect(QDir(base.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot) == QStringList{"in"}, "nothing outside the base path");
    app->activatePage(1); // Back

    expect(QDir().mkpath(base.path() + "/in/a~b/hts-cache"), "mkpath");
    tab->showProject("a~b");
    app->activatePage(2); // Next
    app->writeSettings(false);
    expect(QFile::exists(base.path() + "/in/a~b/hts-cache/winprofile.ini") && !QDir(base.path() + "/in/a_b").exists(),
           "an existing project opens as itself",
           app->currentProject);

    app->activatePage(1); // Back
    app->currentProject = "";
    app->activatePage(0); // the start page
}

// Does the category box keep what the user picked or typed?
static void chosenCategory(HTTraQt *app)
{
    QTemporaryDir base, other;
    writeProjects(app, base.path(), {{"a", "News"}, {"b", "Sport"}});
    app->currentProject = "a";
    app->activatePage(1); // the project page
    NewProjTab *tab = static_cast<NewProjTab *>(app->widgets[1]);
    QComboBox *combo = tab->comboProjCat;

    QKeyEvent down(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
    QCoreApplication::sendEvent(combo, &down);
    app->activatePage(2); // Next
    app->writeSettings(false);
    expect(saved(base, "a") == "Sport", "a category picked from the list is saved", saved(base, "a"));

    app->activatePage(1); // Back
    type(combo->lineEdit(), "Unsaved");
    tab->editBasePath->setText(other.path());
    expect(combo->currentText() == "Unsaved", "a new base path keeps a typed category", combo->currentText());

    app->currentProject = "";
    app->activatePage(0); // the start page
}

// Does a project holding both profiles load hts-cache/winprofile.ini, which saving writes?
static void winprofileFirst(HTTraQt *app)
{
    QTemporaryDir base;
    const QString dir = base.path() + "/both";
    expect(QDir().mkpath(dir + "/hts-cache") && writeText(dir + "/hts-cache/winprofile.ini", "Category=Win\n")
           && writeText(dir + "/linprofile.ini", "Category=Lin\n"), "both profiles", dir);
    app->currentWorkDir = base.path();
    app->currentProject = "both";

    app->getOptions();
    QString category;
    app->GetProfile("Category", category);
    expect(category == "Win", "winprofile.ini beats linprofile.ini", category);

    app->currentProject = "";
}

// Does a loaded proxy login start with its password masked, as in WinHTTrack?
static void proxyPasswordHidden(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["Proxy"] = "u:pw@proxy.lan";
    {
        OptionsDialog d(app);
        expect(d.findChild<QCheckBox *>("labelHide")->isChecked(), "a loaded login ticks Hide password");
        expect(d.findChild<QLineEdit *>("editPass")->echoMode() == QLineEdit::Password, "a loaded password is masked");
    }
    cOptions::prOptions["Proxy"] = ":pw@proxy.lan";
    {
        OptionsDialog d(app);
        expect(d.findChild<QLineEdit *>("editPass")->echoMode() == QLineEdit::Password, "a password with no login is masked");
    }
    cOptions::prOptions["Proxy"] = "proxy.lan";
    {
        OptionsDialog d(app);
        expect(!d.findChild<QCheckBox *>("labelHide")->isChecked(), "no login, Hide password unticked");
        expect(d.findChild<QLineEdit *>("editPass")->echoMode() == QLineEdit::Normal, "no login, the password field is clear");
    }
    cOptions::prOptions["Proxy"] = "";
}

static QStringList qtWarnings;

static void keepWarning(QtMsgType type, const QMessageLogContext &, const QString &text)
{
    if (type != QtDebugMsg && type != QtInfoMsg && !text.contains("propagateSizeHints")) { // the offscreen plugin's own note
        qtWarnings << text;
    }
}

// Does OK refuse a Host aliases box of 1024 UTF-8 bytes or more, keeping its text, as WinHTTrack refuses 1024 characters?
static void hostAliasCap(HTTraQt *app)
{
    app->initOptions();
    const QString loaded(1100, 'z');
    cOptions::prOptions["HostAlias"] = loaded;
    OptionsDialog d(app);
    QPlainTextEdit *box = d.findChild<QPlainTextEdit *>("editHostAlias");
    expect(box->toPlainText() == loaded, "a long loaded alias box is shown as loaded", QString::number(box->toPlainText().size()));

    QStringList boxes;
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &closer, [&boxes] {
        if (QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << m->text();
            m->button(QMessageBox::Yes)->click();
        }
    });
    closer.start(20);
    qtWarnings.clear();
    const QtMessageHandler old = qInstallMessageHandler(keepWarning);
    const QString e(QChar(0xe9)), smile = QString::fromUtf8("\xf0\x9f\x98\x80");
    const struct {
        QString text;
        bool refused;
    } cases[] = {{loaded, true}, {QString(1024, 'a'), true}, {QString(1023, 'a'), false}, {e.repeated(512), true}, {e.repeated(511) + "a", false},
        {smile.repeated(256), true}, {smile.repeated(255) + "abc", false}, {"a.example.com=example.com\n" + QString(1000, 'b'), true}
    };

    for (const auto &c : cases) {
        d.show();
        box->setPlainText(c.text);
        boxes.clear();
        d.findChild<QPushButton *>("buttonOk")->click();
        const QString what = QString("%1 bytes").arg(c.text.toUtf8().size());

        if (c.refused) {
            expect(boxes == QStringList{cTranslator::translate(_HOST_ALIAS_LONG)} && d.isVisible() && box->isVisible() && d.focusWidget() == box && box->toPlainText() == c.text,
                   "OK refuses an alias box of " + what, boxes.join(" | "));
        } else {
            expect(boxes.isEmpty() && !d.isVisible() && cOptions::prOptions["HostAlias"].toString() == c.text, "OK takes an alias box of " + what, boxes.join(" | "));
        }
    }

    // "Save as default" refuses it too, and saves nothing.
    const auto settingsNow = [] {
        QSettings saved = userSettings();
        QMap<QString, QVariant> all;

        for (const QString &k : saved.allKeys()) {
            all[k] = saved.value(k);
        }

        return all;
    };
    const QMap<QString, QVariant> before = settingsNow();
    d.show();
    box->setPlainText(QString(1024, 'a'));
    boxes.clear();
    d.findChild<QPushButton *>("pushDefault")->click();
    expect(boxes == QStringList{cTranslator::translate(_HOST_ALIAS_LONG)} && d.focusWidget() == box, "Save as default refuses an alias box of 1024 bytes", boxes.join(" | "));
    expect(settingsNow() == before, "Save as default saves nothing then");

    qInstallMessageHandler(old);
    expect(qtWarnings.isEmpty(), "the alias checks print no Qt warning", qtWarnings.join(" | "));
}

// Does the Proxy page offer the system proxy, and fill nothing until it is picked?
static void systemProxyOffer(HTTraQt *app)
{
    app->initOptions();
#ifdef Q_OS_WIN
    // Windows reads the proxy from the registry, which a test cannot set.
    OptionsDialog w(app);
    expect(w.findChild<QToolButton *>("systemProxyButton")->isVisibleTo(&w) == !systemProxy().isEmpty(), "the offer shows when Internet Settings has a proxy");
#else
    qunsetenv("http_proxy");
    qunsetenv("HTTP_PROXY");
    {
        OptionsDialog d(app);
        expect(!d.findChild<QToolButton *>("systemProxyButton")->isVisibleTo(&d), "no system proxy, no offer");
    }

    qputenv("http_proxy", "http://u:p%40x@proxy.lan:3128/");
    OptionsDialog d(app);
    QToolButton *offer = d.findChild<QToolButton *>("systemProxyButton");
    QLineEdit *host = d.findChild<QLineEdit *>("editProxy");
    QLineEdit *port = d.findChild<QLineEdit *>("editPort");
    expect(offer->isVisibleTo(&d) && (offer->focusPolicy() & Qt::TabFocus) && offer->minimumSize().width() >= 24 && offer->minimumSize().height() >= 24,
           "http_proxy is offered by a button Tab reaches, of at least 24 by 24 pixels");
    expect(host->text().isEmpty() && port->text().isEmpty(), "the offer fills nothing by itself", port->text());
    expect(nextTabStop(host) == offer && nextTabStop(offer) == port, "Tab goes from the proxy address to the offer, then to the port");

    QComboBox *type = d.findChild<QComboBox *>("comboProxyType");
    type->setCurrentIndex(1);

    expect(offer->toolTip() == "Use the system proxy: proxy.lan:3128" && offer->accessibleName() == offer->toolTip(), "the offer names the proxy",
           offer->toolTip());
    QTest::keyClick(offer, Qt::Key_Space);

    expect(type->currentIndex() == 0, "picking it sets the type to HTTP");
    expect(d.findChild<QLineEdit *>("editPass")->echoMode() == QLineEdit::Password, "picking a proxy login masks its password");

    expect(host->text() == "proxy.lan" && port->text() == "3128", "picking it fills host and port", host->text() + " " + port->text());
    expect(d.findChild<QLineEdit *>("editLogin")->text() == "u" && d.findChild<QLineEdit *>("editPass")->text() == "p@x", "and the decoded login");
    d.findChild<QPushButton *>("buttonOk")->click();
    expect(cOptions::prOptions["Proxy"].toString() == "u:p%40x@proxy.lan", "OK saves the proxy", cOptions::prOptions["Proxy"].toString());
    expect(cOptions::prOptions["Port"].toString() == "3128", "OK saves the port", cOptions::prOptions["Port"].toString());
    {
        OptionsDialog again(app);
        again.findChild<QLineEdit *>("editPort")->clear();
        again.getFromGUI();
        expect(cOptions::prOptions["Port"].toInt() == -1, "an emptied port is unset", cOptions::prOptions["Port"].toString());
    }
    qunsetenv("http_proxy");
#endif
}

// Does the second warning survive a mirror that ends while the first one is open?
static void mirrorEndsUnderWarning(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["Sockets"] = 99; // above the cap, so the second box reports it
    cOptions::prOptions["WildCardFilters"] = QString("+*.gif " + QString(32000, 'a')); // unreadable but untouched, so no error
    app->engine.newOpt();
    app->engine.thread.reset(new QThread); // never started, so the window thinks a mirror runs
    app->engine.opt()->state._hts_in_mirror = 1;

    QStringList boxes;
    QString caps;
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &closer, [app, &boxes, &caps] {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());

        if (box == nullptr) {
            return;
        }

        boxes << box->text();

        if (app->engine.opt() != NULL) { // as threadFinished() does
            caps = cTranslator::translate(_LIVE_CAPS).arg(app->engine.opt()->maxsoc).arg(app->engine.opt()->maxrate).arg(app->engine.opt()->maxconn);
            app->engine.freeOpt();
        }

        box->button(QMessageBox::Yes)->click();
    });
    closer.start(20);
    QMetaObject::invokeMethod(app, "setOptions");
    app->engine.thread.reset();
    expect(boxes.size() == 1 && boxes.value(0).contains("-c99"), "only the caps warning shows, and the mirror ends under it", boxes.join(" | "));
    expect(!caps.isEmpty() && boxes.value(0).contains(caps), "the warning gives the caps", caps);
}


// Lists the inputs of each page whose enabled state is not @p expected, but for the "page/object" inputs in @p liveNames, which stay enabled.
static QStringList wrongInputs(const OptionsDialog &d, const QStringList &pageNames, bool expected, const QStringList &liveNames = {})
{
    QList<QWidget *> live;
    QStringList wrong;

    for (const QString &name : liveNames) {
        const QStringList parts = name.split('/');
        QWidget *page = d.findChild<QWidget *>(parts[0]);
        QWidget *w = page != nullptr ? page->findChild<QWidget *>(parts[1]) : nullptr;

        if (w == nullptr) {
            wrong << name + " missing";
        } else {
            live << w;
        }
    }

    for (const QString &name : pageNames) {
        QWidget *page = d.findChild<QWidget *>(name);

        if (page == nullptr) {
            wrong << name + " missing";
            continue;
        }

        int inputs = 0;

        for (QWidget *w : page->findChildren<QWidget *>()) {
            const QGroupBox *group = qobject_cast<QGroupBox *>(w);

            if (!w->inherits("QAbstractButton") && !w->inherits("QComboBox") && !w->inherits("QLineEdit")
                    && !w->inherits("QTextEdit") && !w->inherits("QPlainTextEdit") && !w->inherits("QAbstractSpinBox")
                    && (group == nullptr || !group->isCheckable())) {
                continue;
            }

            // A combo box's own line edit follows the combo box.
            if (w->objectName().isEmpty() && w->parentWidget()->inherits("QComboBox")) {
                continue;
            }

            inputs++;
            const bool want = live.contains(w) || expected;

            if (w->isEnabledTo(&const_cast<OptionsDialog &>(d)) != want) {
                wrong << name + "/" + w->objectName();
            }
        }

        if (inputs == 0) {
            wrong << name + " has no inputs";
        }
    }

    return wrong;
}

// During a mirror, are the inputs the engine does not take live greyed, on every page?
static void livePages(HTTraQt *app)
{
    const QStringList pages = {"linksForm", "buildForm", "rulezForm", "limitsForm", "proxyForm", "expertsForm",
                               "mimeForm", "flowForm", "spiderForm", "browserForm", "logForm"
                              };
    const QStringList liveNames = {
        // Test all links, Try to catch all URLs, Get non-HTML files near a link
        "linksForm/label1021", "linksForm/label1023", "linksForm/label1022",
        // No error pages, No external pages, Delete local files that were removed from the site
        "buildForm/label1034", "buildForm/label1035", "buildForm/label1036",
        // Connections, Timeout, Retries, Minimum rate, Cancel on timeout, Cancel slow transfers
        "flowForm/labelConn", "flowForm/labelTimeout", "flowForm/labelRetries", "flowForm/label1055",
        "flowForm/label1031_2", "flowForm/label1032",
        // Maximum mirror time, transfer rate, connections a second, HTML size, other size, mirror size, pause after
        "limitsForm/comboMaxTime", "limitsForm/comboMaxTransf", "limitsForm/comboMaxConn", "limitsForm/editMaxHtml",
        "limitsForm/editMaxNHtml", "limitsForm/editMaxSize", "limitsForm/editPause",
        // User-Agent and its operating system
        "browserForm/label1053", "browserForm/label1053_2",
        // The Scan Rules box and the inputs that edit it
        "rulezForm/scanList", "rulezForm/label1021_3", "rulezForm/label1022_2", "rulezForm/label1023",
        "rulezForm/comboBox2008", "rulezForm/lineEdit356", "rulezForm/label1094", "rulezForm/label1093",
    };

    app->initOptions();
    cOptions::prOptions["Sitemap"] = 1; // so their dependent inputs start enabled
    cOptions::prOptions["Warc"] = 1;
    cOptions::prOptions["SingleFile"] = 1;
    {
        OptionsDialog d(app);
        const QStringList wrong = wrongInputs(d, pages, true);
        // Clean URLs, Manifest and the mail archive cannot go with single-file, see buildoptions_test and logoptions_test.
        expect(wrong == QStringList({"buildForm/checkCleanUrls", "logForm/checkMailIndex", "logForm/checkManifest"}), "with no mirror, every input is enabled",
               wrong.join(" "));
    }

    app->engine.newOpt(); // as during a mirror
    {
        OptionsDialog d(app);
        const QStringList wrong = wrongInputs(d, pages, false, liveNames);
        expect(wrong.isEmpty(), "during a mirror, only live inputs stay enabled", wrong.join(" "));

        for (const char *button : {"buttonOk", "buttonCancel", "pageList"}) {
            QWidget *w = d.findChild<QWidget *>(button);
            expect(w != nullptr && w->isEnabledTo(&d), QString("during a mirror, %1 stays enabled").arg(button));
        }

        // A live combo box must still open its list.
        QComboBox *conn = d.findChild<QComboBox *>("labelConn");
        expect(conn->view()->isEnabledTo(conn->view()->window()) && conn->lineEdit() != nullptr
               && conn->lineEdit()->isEnabledTo(&d), "during a mirror, a live combo box stays usable");
    }
    app->engine.freeOpt();
}


// Do the limit and proxy port fields take the values WinHTTrack takes, and keep a bad port from the engine?
static void limitAndPortFields(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    QComboBox *conn = d.findChild<QComboBox *>("comboMaxConn");
    QComboBox *links = d.findChild<QComboBox *>("comboMaxLinks");
    QLineEdit *port = d.findChild<QLineEdit *>("editPort");
    d.findChild<QLineEdit *>("editProxy")->setText("proxy.lan");
    type(conn->lineEdit(), "0.5");
    Q_EMIT conn->lineEdit()->editingFinished();
    expect(conn->findText("0.5") >= 0, "0.5 connections per second are taken", conn->currentText());
    type(links->lineEdit(), "6000000");
    Q_EMIT links->lineEdit()->editingFinished();
    expect(links->findText("6000000") >= 0, "6000000 links are taken", links->currentText());
    type(port, "8a0");
    expect(port->text() == "80", "the port takes digits only", port->text());
    d.findChild<QPushButton *>("buttonOk")->click();
    expect(cOptions::prOptions["MaxConn"].toDouble() == 0.5, "0.5 connections per second", cOptions::prOptions["MaxConn"].toString());
    expect(cOptions::prOptions["MaxLinks"].toInt() == 6000000, "6000000 links", cOptions::prOptions["MaxLinks"].toString());
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    QStringList args = app->engineArguments(0);
    expect(args.contains("-%c0.5") && args.contains("-#L6000000") && args.contains("proxy.lan:80"), "the engine gets them", args.join(' '));

    OptionsDialog again(app);
    again.findChild<QLineEdit *>("editPort")->setText("99999"); // A loaded profile or the system proxy can set it so.
    again.findChild<QPushButton *>("buttonOk")->click();
    args = app->engineArguments(0);
    expect(!args.join(' ').contains("99999"), "an out-of-range port stays out of the engine arguments", args.join(' '));
}


// Does a typed "host:port" move its port to the port field, as in WinHTTrack?
static void proxyHostPort(HTTraQt *app)
{
    app->initOptions();
    {
        OptionsDialog d(app);
        QLineEdit *address = d.findChild<QLineEdit *>("editProxy");
        address->setText("proxy.lan:3128");
        Q_EMIT address->editingFinished();
        expect(address->text() == "proxy.lan" && d.findChild<QLineEdit *>("editPort")->text() == "3128", "leaving the address moves its port", address->text());
    }
    {
        OptionsDialog d(app);
        QLineEdit *address = d.findChild<QLineEdit *>("editProxy");
        QLineEdit *port = d.findChild<QLineEdit *>("editPort");
        port->setText("8080");
        address->setText("http://proxy.lan:3128/x");
        Q_EMIT address->editingFinished();
        expect(address->text() == "http://proxy.lan" && port->text() == "3128", "leaving the address drops its path", address->text());
        port->setText("8080");
        address->setText("user:secret");
        Q_EMIT address->editingFinished();
        expect(address->text() == "user:secret" && port->text() == "8080", "leaving a half-typed login keeps the password out of Port", address->text());
        d.findChild<QComboBox *>("comboProxyType")->setCurrentIndex(1); // SOCKS5
        address->setText("socks5://proxy.lan");
        Q_EMIT address->editingFinished();
        expect(address->text() == "proxy.lan", "the SOCKS5 type drops a typed socks5://", address->text());
    }
    {
        OptionsDialog d(app);
        d.findChild<QLineEdit *>("editProxy")->setText("proxy.lan:8081"); // OK with no focus change
        d.findChild<QPushButton *>("buttonOk")->click();
    }
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    const QStringList args = app->engineArguments(0);
    expect(cOptions::prOptions["Proxy"] == "proxy.lan" && cOptions::prOptions["Port"].toInt() == 8081 && args.contains("proxy.lan:8081"), "OK saves the address and its port apart", args.join(' '));
}


// Does an empty proxy port show the engine's default port for the typed proxy?
static void proxyPortHint(HTTraQt *app)
{
    app->initOptions();
    {
        OptionsDialog d(app);
        const QString hint = d.findChild<QLineEdit *>("editPort")->placeholderText();
        expect(hint == "8080", "a dialog opened with no proxy hints port 8080", hint);
    }
    cOptions::prOptions["Proxy"] = QString("socks5://proxy.lan");
    OptionsDialog d(app);
    QLineEdit *address = d.findChild<QLineEdit *>("editProxy");
    QLineEdit *port = d.findChild<QLineEdit *>("editPort");
    expect(port->text().isEmpty() && port->placeholderText() == "1080", "a loaded SOCKS5 proxy hints port 1080", port->placeholderText());
    address->setText("proxy.lan");
    expect(port->placeholderText() == "8080", "an HTTP proxy hints port 8080", port->placeholderText());
    d.findChild<QComboBox *>("comboProxyType")->setCurrentIndex(1); // SOCKS5
    expect(port->placeholderText() == "1080", "the SOCKS5 type hints port 1080", port->placeholderText());
    d.findChild<QComboBox *>("comboProxyType")->setCurrentIndex(0);
    address->clear();
    expect(port->placeholderText() == "8080", "no proxy hints port 8080", port->placeholderText());
}


// Do the Build page's user-defined structure prompts and its Cancel act as in WinHTTrack?
static void userStructure(HTTraQt *app)
{
    const int userRow = cOptions::userStructureRow;
    const int otherRow = 5;
    QStringList asked; // the text of each message box, in order
    QMap<QString, QString> buttons; // question -> "Yes label | No label"
    QString opened;    // the text the build-string dialog opened on
    QString typed;     // the text then typed into it
    bool answerYes = false;
    QTimer answerer;
    QObject::connect(&answerer, &QTimer::timeout, &answerer, [&] {
        QWidget *w = QApplication::activeModalWidget();

        if (QMessageBox *box = qobject_cast<QMessageBox *>(w)) {
            asked << box->text();
            QAbstractButton *no = box->button(QMessageBox::No);

            if (no != nullptr) {
                buttons[box->text()] = box->button(QMessageBox::Yes)->text().remove('&') + " | " + no->text().remove('&');
            }

            (answerYes || no == nullptr ? box->button(QMessageBox::Yes) : no)->click();
        } else if (w != nullptr && w->objectName() == "BuildStringDialog") {
            QLineEdit *edit = w->findChild<QLineEdit *>("lineEdit");
            opened = edit->text();
            edit->setText(typed);
            w->findChild<QPushButton *>("okButton")->click();
        }
    });
    answerer.start(20);
    const auto saved = [] {
        return cOptions::prOptions["BuildString"].toString();
    };
    const auto pick = [](QComboBox *box, int row) { // as a click in the list
        box->setCurrentIndex(row);
        Q_EMIT box->activated(row);
    };

    app->initOptions();
    cOptions::prOptions["BuildString"] = QString("%h/old");
    {
        OptionsDialog d(app);
        const QString ellipsis(QChar(0x2026));
        expect(d.findChild<QPushButton *>("label1209")->text().remove('&') == "User-defined structure" + ellipsis
               && d.findChild<QPushButton *>("buttonAcceptHeaders")->text().remove('&') == "Accept headers" + ellipsis,
               "the buttons that open a dialog end with an ellipsis", d.findChild<QPushButton *>("label1209")->text());
        d.findChild<QPushButton *>("buttonOk")->click();
    }
    expect(saved() == "%h/old", "OK alone keeps the build string", saved());
    {
        OptionsDialog d(app);
        QComboBox *build = d.findChild<QComboBox *>("label1045");
        pick(build, otherRow);
        typed = "%h/new";
        d.findChild<QPushButton *>("label1209")->click();
        expect(opened == "%h/old", "the build-string dialog opens on the saved string", opened);
        expect(asked == QStringList{cTranslator::translate(_USERDEF_SELECT)}, "OK on the build string asks to select it", asked.join(" | "));
        expect(build->currentIndex() == otherRow, "No keeps the structure", QString::number(build->currentIndex()));
        expect(saved() == "%h/old", "the build string waits for OK", saved());
        d.findChild<QPushButton *>("buttonCancel")->click();
    }
    expect(saved() == "%h/old", "Cancel keeps the old build string", saved());
    {
        OptionsDialog d(app);
        d.findChild<QPushButton *>("label1209")->click();
        d.findChild<QPushButton *>("buttonOk")->click();
    }
    expect(saved() == "%h/new", "No, then OK, saves the typed string", saved());

    asked.clear();
    answerYes = true;
    typed = "%h/yes";
    {
        OptionsDialog d(app);
        QComboBox *build = d.findChild<QComboBox *>("label1045");
        d.findChild<QPushButton *>("label1209")->click();
        expect(asked == QStringList({cTranslator::translate(_USERDEF_SELECT), cTranslator::translate(_USERDEF_CHECK)}), "Yes selects it and warns", asked.join(" | "));
        expect(build->currentIndex() == userRow, "Yes selects the user-defined structure", QString::number(build->currentIndex()));
        asked.clear();
        pick(build, userRow);
        expect(asked.isEmpty(), "picking the shown row does not ask again", asked.join(" | "));
        d.findChild<QPushButton *>("buttonOk")->click();
    }
    expect(saved() == "%h/yes" && cOptions::prOptions["Build"].toInt() == userRow, "OK saves the build string and the structure",
           saved() + " " + cOptions::prOptions["Build"].toString());

    for (const bool sure : {false, true}) {
        app->initOptions();
        asked.clear();
        answerYes = sure;
        OptionsDialog d(app);
        QComboBox *build = d.findChild<QComboBox *>("label1045");
        pick(build, otherRow);
        expect(asked.isEmpty(), "picking another row does not ask", asked.join(" | "));
        pick(build, userRow);
        const QString what = sure ? "Yes" : "No";
        expect(asked == QStringList{cTranslator::translate(_USERDEF_CONFIRM)}, what + ": picking the last row asks", asked.join(" | "));
        expect(build->currentIndex() == (sure ? userRow : otherRow), what + " on the last row", QString::number(build->currentIndex()));
    }

    asked.clear();
    answerYes = false;
    cOptions::prOptions["Build"] = userRow;
    {
        OptionsDialog d(app);
        QComboBox *build = d.findChild<QComboBox *>("label1045");
        pick(build, userRow);
        expect(asked.isEmpty() && build->currentIndex() == userRow, "picking the loaded user-defined row again keeps it", asked.join(" | "));
    }

    // Outside Windows, the questions name their action.
    const auto word = [](int key) {
        return cTranslator::translate(key);
    };
#ifdef Q_OS_WIN
    const QString confirmWant = word(_YES) + " | " + word(_NO), selectWant = confirmWant;
#else
    const QString confirmWant = word(_USE_VERB) + " | " + word(_CANCEL), selectWant = word(_USE_VERB) + " | " + word(_NOT_NOW);
#endif
    expect(buttons.value(word(_USERDEF_CONFIRM)) == confirmWant, "the structure confirm reads Use and Cancel", buttons.value(word(_USERDEF_CONFIRM)));
    expect(buttons.value(word(_USERDEF_SELECT)) == selectWant, "the structure select reads Use and Not now", buttons.value(word(_USERDEF_SELECT)));

    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly) && catalog.write("LANGUAGE_NAME\r\nTest\r\nOptions\r\nOptionen\r\nOK\r\nJa\r\nCancel\r\nAbbrechen\r\n") > 0, "write a catalog");
    catalog.close();
    cTranslator tr;
    tr.loadTranslation(catalog.fileName());
    {
        BuildStringDialog d(app, QString());
        const QString texts = d.findChild<QLabel *>("optionsLabel")->text() + " " + d.okButton->text() + " " + d.pushButton->text();
        expect(noAlt(texts) == "Optionen Ja Abbrechen", "the build-string dialog is translated", texts);
    }
    tr.loadTranslation(QString()); // back to English
}


// Does userStructureDropped() say when the engine refuses the user-defined structure?
static void userStructureDroppedRows(HTTraQt *app)
{
    const struct {
        int build;
        const char *text;
        bool dropped;
    } rows[] = {{cOptions::userStructureRow, "-x", true}, {cOptions::userStructureRow, "", true}, {cOptions::userStructureRow, "(none)", true}, {cOptions::userStructureRow, "%h%p/%n.%t", false},
        {cOptions::userStructureRow, "-abc", false}, {3, "-x", false}
    };

    for (const auto &r : rows) {
        app->initOptions();
        cOptions::prOptions["Build"] = r.build;
        cOptions::prOptions["BuildString"] = QString(r.text);
        expect(app->userStructureDropped() == r.dropped, QString("structure %1 with [%2]").arg(r.build).arg(r.text), r.dropped ? "should be dropped" : "should be used");
    }
}


// Does the connections-per-second box take only what OK can save, with the locale's decimal sign?
static void connPerSecondField(HTTraQt *app)
{
    QLocale::setDefault(QLocale(QLocale::French));
    app->initOptions();
    OptionsDialog d(app);
    QComboBox *conn = d.findChild<QComboBox *>("comboMaxConn");
    type(conn->lineEdit(), " 1e3");
    expect(conn->currentText() == "13", "connections per second take digits only", conn->currentText());
    type(conn->lineEdit(), "0,5");
    Q_EMIT conn->lineEdit()->editingFinished();
    expect(conn->findText("0,5") >= 0, "the connections list keeps 0,5", conn->currentText());
    d.getFromGUI();
    expect(cOptions::prOptions["MaxConn"].toDouble() == 0.5, "0,5 connections per second", cOptions::prOptions["MaxConn"].toString());
    QLocale::setDefault(QLocale::c());
}

// Does a typed limit join its list in numeric order, with Return and with a focus change, and a refused one stay out?
static void typedLimits(HTTraQt *app)
{
    for (const bool enter : {true, false}) {
        for (const char *name : {"labelTimeout", "labelRetries", "comboMaxDep", "comboMaxTransf"}) {
            app->initOptions();
            OptionsDialog d(app);
            QComboBox *box = d.findChild<QComboBox *>(name);
            const QString what = QString(name) + (enter ? " with Return" : " with a focus change");

            for (const char *typed : {"9", "10", "abc"}) {
                box->lineEdit()->selectAll();
                QTest::keyClicks(box->lineEdit(), typed);

                if (enter) {
                    QTest::keyClick(box->lineEdit(), Qt::Key_Return);
                } else {
                    QFocusEvent out(QEvent::FocusOut, Qt::TabFocusReason);
                    QCoreApplication::sendEvent(box->lineEdit(), &out);
                }
            }

            QStringList items;
            bool ascending = true;

            for (int i = 0; i < box->count(); i++) {
                items << box->itemText(i);
                ascending = ascending && (i < 2 || box->itemText(i - 1).toDouble() < box->itemText(i).toDouble());
            }

            expect(ascending && box->findText("9") >= 0 && box->findText("10") >= 0, what + ": 9 and 10 join the list in order", items.join(' '));
            expect(box->findText("abc") < 0, what + ": abc is refused", items.join(' '));
        }
    }

    QLocale::setDefault(QLocale(QLocale::French));
    app->initOptions();
    OptionsDialog d(app);
    QComboBox *rate = d.findChild<QComboBox *>("comboMaxTransf");
    rate->lineEdit()->selectAll();
    QTest::keyClicks(rate->lineEdit(), "0,3");
    QTest::keyClick(rate->lineEdit(), Qt::Key_Return);
    expect(rate->findText("0,3") == rate->findText("0.1") + 1, "a French 0,3 MB/s comes after 0.1", rate->itemText(rate->findText("0.1") + 1));
    QLocale::setDefault(QLocale::c());
}

static void typeIn(QComboBox *box, const QString &text)
{
    box->lineEdit()->selectAll();
    QTest::keyClick(box->lineEdit(), Qt::Key_Backspace);
    QTest::keyClicks(box->lineEdit(), text);
}

static void commit(QComboBox *box, bool enter)
{
    if (enter) {
        QTest::keyClick(box->lineEdit(), Qt::Key_Return);
    } else {
        QFocusEvent out(QEvent::FocusOut, Qt::TabFocusReason);
        QCoreApplication::sendEvent(box->lineEdit(), &out);
    }
}

// Does every number box list a value in its range, keep a refused one shown and out of the list, and save what it shows?
static void typedNumbers(HTTraQt *app)
{
    const struct {
        const char *name;
        const char *key;
        double min;
        double max;
        bool decimal;
        const char *maxText;
        const char *pastMax;
    } boxes[] = {
        {"labelConn", "Sockets", 1, 999, false, "999", "1000"},
        {"labelTimeout", "TimeOut", 0, 1200, false, "1200", "1201"},
        {"labelRetries", "Retry", 0, 99, false, "99", "100"},
        {"comboMaxTime", "MaxTime", 0, 99999, false, "99999", "100000"},
        {"comboMaxConn", "MaxConn", 0, FLT_MAX, true, "340282346638528859811704183484516925440", "340282346638528959811704183484516925440"},
        {"comboMaxDep", "Depth", 0, 9999, false, "9999", "10000"},
        {"comboMaxExtDep", "ExtDepth", 0, 9999, false, "9999", "10000"},
        {"comboMaxLinks", "MaxLinks", 0, INT_MAX, false, "2147483647", "2147483648"},
        {"comboMaxTransf", "MaxRate", 0, 1000, true, "1000", "1000.1"},
    };

    for (const auto &b : boxes) {
        const QString min = QString::number(b.min, 'f', 0);

        for (const QString &typed : {QString(), QString("-1"), min, QString(b.maxText), QString(b.pastMax), QString("abc"), QString("1.5")}) {
            for (const bool enter : {true, false}) {
                app->initOptions();
                OptionsDialog d(app);
                QComboBox *box = d.findChild<QComboBox *>(b.name);
                const QString what = QString("%1 typed \"%2\" with %3").arg(b.name, typed, enter ? "Return" : "a focus change");
                typeIn(box, "5");
                commit(box, enter);
                expect(box->currentText() == "5", what + ": 5 is taken first", box->currentText());

                typeIn(box, typed);
                const QString shown = box->lineEdit()->text(); // what the validator let through
                bool ok;
                const double value = b.decimal ? shown.toDouble(&ok) : shown.toInt(&ok);
                const bool accepted = ok && value >= b.min && value <= b.max;
                const bool isNew = box->findText(shown) < 0;
                const int before = box->count();
                commit(box, enter);
                expect(box->currentText() == shown, what + ": the box shows it as typed", box->currentText());
                expect(box->count() == before + (accepted && isNew ? 1 : 0), what + ": only a new accepted value joins the list",
                       QString("%1 then %2").arg(before).arg(box->count()));
                QStringList items;
                bool ascending = true;

                for (int i = 0; i < box->count(); i++) {
                    items << box->itemText(i);
                    ascending = ascending && (i < 2 || box->itemText(i - 1).toDouble() < box->itemText(i).toDouble());
                }

                expect(ascending, what + ": the list stays in order", items.join(' '));

                d.getFromGUI();
                const double saved = cOptions::prOptions[b.key].toDouble();
                expect(saved == (ok ? value : -1), what + ": OK saves what the box shows", cOptions::prOptions[b.key].toString());
            }
        }
    }
}


// Do the size, rate and pause fields take numbers in bytes or MB, and does OK refuse one it cannot save?
static void sizeAndPauseFields(HTTraQt *app)
{
    QLocale::setDefault(QLocale(QLocale::French));
    app->initOptions();
    OptionsDialog d(app);
    QLineEdit *html = d.findChild<QLineEdit *>("editMaxHtml");
    QComboBox *rateBox = d.findChild<QComboBox *>("comboMaxTransf");
    QLineEdit *rate = rateBox->lineEdit();
    QLineEdit *pause = d.findChild<QLineEdit *>("editPause");
    type(html, "10MB");
    expect(html->text() == "10", "the HTML size takes digits only", html->text());
    type(d.findChild<QLineEdit *>("editMaxSize"), "1,5");
    QLineEdit *other = d.findChild<QLineEdit *>("editMaxNHtml");
    type(other, "1,000");
    type(rate, "0,5x");
    expect(rate->text() == "0,5", "the rate takes a comma", rate->text());
    Q_EMIT rate->editingFinished();
    expect(rateBox->currentText() == "0.5", "a French 0,5 picks the 0.5 rate", rateBox->currentText());
    type(pause, "4000000000");
    expect(pause->text() == "4000000000", "the pause takes ten digits", pause->text());
    expect(d.findChild<QLabel *>("label65535_3_2")->text() == "B", "the pause is in bytes", d.findChild<QLabel *>("label65535_3_2")->text());
    d.getFromGUI();
    expect(cOptions::prOptions["MaxAll"].toDouble() == 1.5, "a site limit of 1,5 MB", cOptions::prOptions["MaxAll"].toString());
    expect(cOptions::prOptions["MaxOther"].toDouble() == 1, "a French 1,000 MB is 1 MB", cOptions::prOptions["MaxOther"].toString());
    other->clear(); // unreadable once the locale is English
    expect(cOptions::prOptions["MaxRate"].toDouble() == 0.5, "a rate of 0,5 MB/s", cOptions::prOptions["MaxRate"].toString());
    expect(cOptions::prOptions["MaxWait"].toLongLong() == 4000000000LL, "a pause of 4000000000 bytes, past 2^31", cOptions::prOptions["MaxWait"].toString());
    cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
    expect(app->engineArguments(0).contains("-G4000000000"), "the engine gets the pause", app->engineArguments(0).join(' '));

    // OK refuses a number it cannot save, with an error on its field.
    QStringList boxes;
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &closer, [&boxes] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << box->text();
            box->button(QMessageBox::Yes)->click();
        }
    });
    closer.start(20);
    QLocale::setDefault(QLocale(QLocale::English));
    QLineEdit *size = d.findChild<QLineEdit *>("editMaxSize");
    type(size, "1,000");
    expect(size->text() == "1000", "an English comma cannot be typed", size->text());
    size->setText("1.5");
    rate->setText("0.5");
    QLineEdit *minRate = d.findChild<QLineEdit *>("label1055");
    type(minRate, "5k");
    expect(minRate->text() == "5", "the minimum rate takes digits only", minRate->text());
    const struct {
        QLineEdit *edit;
        const char *text;
    } bad[] = {{pause, "99999999999999999999"}, {minRate, "99999999999"}, {size, "1,5"}, {size, "1,000"}, {size, "1.000,5"}};

    for (const auto &b : bad) {
        const QString good = b.edit->text();
        d.show();
        b.edit->selectAll();
        b.edit->insert(b.text); // a paste
        if (b.edit->text() != b.text) {
            b.edit->setText(b.text); // a value the validator refuses can still come from a profile
        }
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(boxes == QStringList{cTranslator::translate(_NUMBER_REFUSED)} && d.isVisible() && b.edit->text() == b.text && d.focusWidget() == b.edit && b.edit->isVisible(), QString("OK refuses %1 on its field").arg(b.text), boxes.join(" | "));
        expect(cOptions::prOptions["MaxWait"].toLongLong() == 4000000000LL && cOptions::prOptions["MaxAll"].toDouble() == 1.5, QString("%1 changes no option").arg(b.text));
        b.edit->setText(good);
        boxes.clear();
    }

    // "Save as default" refuses it too, and saves nothing.
    QSettings saved = userSettings();
    QMap<QString, QVariant> before;

    for (const QString &k : saved.allKeys()) {
        before[k] = saved.value(k);
    }

    type(pause, "99999999999999999999");
    d.findChild<QPushButton *>("pushDefault")->click();
    saved.sync();
    QMap<QString, QVariant> after;

    for (const QString &k : saved.allKeys()) {
        after[k] = saved.value(k);
    }

    expect(boxes == QStringList{cTranslator::translate(_NUMBER_REFUSED)} && d.focusWidget() == pause, "Save as default refuses 99999999999999999999", boxes.join(" | "));
    expect(after == before && cOptions::prOptions["MaxWait"].toLongLong() == 4000000000LL, "Save as default saves nothing then");
    pause->setText("4000000000");
    boxes.clear();

    d.findChild<QPushButton *>("buttonOk")->click();
    expect(boxes.isEmpty() && !d.isVisible(), "OK takes the fields once they read", boxes.join(" | "));

    QLocale::setDefault(QLocale::c());
}


// Does OK, or "Save as default", refuse a number out of its range, name the range and save nothing?
static void rangeRefused(HTTraQt *app)
{
    QStringList boxes;
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &closer, [&boxes] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << box->text();
            box->button(QMessageBox::Yes)->click();
        }
    });
    closer.start(20);
    app->initOptions();
    const QVariant timeout = cOptions::prOptions["TimeOut"];
    OptionsDialog d(app);
    d.show();
    QComboBox *box = d.findChild<QComboBox *>("labelTimeout");
    QLocale::setDefault(QLocale(QLocale::English)); // "1,200" would have a group separator
    const QString range = cTranslator::translate(_NUMBER_RANGE).arg("0", "1200");

    for (const QString typed : {"2000", "9999"}) { // the second refusal lost the selection on close
        typeIn(box, typed);
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(boxes == QStringList{range} && d.isVisible() && (d.focusWidget() == box || d.focusWidget() == box->lineEdit()) && box->lineEdit()->selectedText() == typed, "OK refuses " + typed + ", selects it and names the range", boxes.join(" | "));
        expect(cOptions::prOptions["TimeOut"] == timeout, "OK saves no option for " + typed, cOptions::prOptions["TimeOut"].toString());
        boxes.clear();
    }

    QSettings saved = userSettings();
    const QStringList keys = saved.allKeys();
    QMap<QString, QVariant> before;

    for (const QString &k : keys) {
        before[k] = saved.value(k);
    }

    d.findChild<QPushButton *>("pushDefault")->click();
    saved.sync();
    QMap<QString, QVariant> after;

    for (const QString &k : saved.allKeys()) {
        after[k] = saved.value(k);
    }

    expect(boxes == QStringList{range} && after == before, "Save as default refuses it and saves nothing", boxes.join(" | "));
    boxes.clear();
    typeIn(box, "1200");
    QComboBox *links = d.findChild<QComboBox *>("comboMaxLinks"); // on the Limits page, with a 10-digit maximum
    typeIn(links, "2147483648");
    d.findChild<QPushButton *>("buttonOk")->click();
    expect(boxes == QStringList{cTranslator::translate(_NUMBER_RANGE).arg("0", "2147483647")} && links->isVisible(), "OK refuses a Limits value past 2147483647", boxes.join(" | "));
    boxes.clear();
    typeIn(links, "");
    QComboBox *rate = d.findChild<QComboBox *>("comboMaxConn"); // its range ends at FLT_MAX
    typeIn(rate, "340282346638528959811704183484516925440");
    d.findChild<QPushButton *>("buttonOk")->click();
    expect(boxes == QStringList{cTranslator::translate(_NUMBER_REFUSED)}, "OK refuses a rate past FLT_MAX without the range", boxes.join(" | "));
    boxes.clear();
    typeIn(rate, "");
    d.findChild<QPushButton *>("buttonOk")->click();
    expect(boxes.isEmpty() && !d.isVisible() && cOptions::prOptions["TimeOut"].toInt() == 1200, "OK takes 1200", boxes.join(" | "));

    // The engine takes a loaded value past the range, so OK keeps it.
    cOptions::prOptions["TimeOut"] = 3600;
    OptionsDialog loaded(app);
    loaded.show();
    loaded.findChild<QPushButton *>("buttonOk")->click();
    expect(boxes.isEmpty() && cOptions::prOptions["TimeOut"].toInt() == 3600, "OK keeps a loaded 3600", boxes.join(" | "));
    QLocale::setDefault(QLocale::c());
}


// Does "Save as default" change the defaults only, so Cancel still leaves the project as it was?
static void saveDefaultKeepsProject(HTTraQt *app)
{
    QTimer answerer; // types the build string, answers No to selecting it, and saveAnswer to saving the defaults
    int asked = 0;
    QMessageBox::StandardButton saveAnswer = QMessageBox::No;
    QObject::connect(&answerer, &QTimer::timeout, &answerer, [&asked, &saveAnswer] {
        QWidget *w = QApplication::activeModalWidget();

        if (QMessageBox *box = qobject_cast<QMessageBox *>(w)) {
            const bool saving = box->text() == cTranslator::translate(_SAVEDEFAULT);
            asked += saving && box->defaultButton() == box->button(QMessageBox::No);
            box->button(saving ? saveAnswer : QMessageBox::No)->click();
        } else if (w != nullptr && w->objectName() == "BuildStringDialog") {
            w->findChild<QLineEdit *>("lineEdit")->setText("%h/default");
            w->findChild<QPushButton *>("okButton")->click();
        }
    });
    answerer.start(20);
    cOptions::prOptions["Near"] = 0;
    cOptions::prOptions["BuildString"] = QString("%h/project");
    OptionsDialog d(app);
    d.findChild<QCheckBox *>("label1022")->setChecked(true);
    d.findChild<QPushButton *>("label1209")->click(); // the build string is saved by the page's own code, not the widget table
    userSettings().remove("Near");
    userSettings().remove("BuildString");
    d.findChild<QPushButton *>("pushDefault")->click();
    expect(asked == 1 && !userSettings().contains("Near") && !userSettings().contains("BuildString"),
           "Save as default asks first with No as default, and No saves nothing");
    saveAnswer = QMessageBox::Yes;
    d.findChild<QPushButton *>("pushDefault")->click();
    const auto projectKept = [] {
        return cOptions::prOptions["Near"].toInt() == 0 && cOptions::prOptions["BuildString"] == "%h/project";
    };
    QString savedBuild = userSettings().value("BuildString").toString();
    cOptions::profile_decode(savedBuild);
    expect(userSettings().value("Near").toInt() == 1 && savedBuild == "%h/default", "Save as default saves the box and the build string", savedBuild);
    expect(projectKept(), "Save as default leaves the project's options alone");
    d.reject();
    expect(projectKept(), "Cancel after Save as default keeps the project's options");
    userSettings().remove("Near");
    userSettings().remove("BuildString");
}


// Does the dialog show and clear a pause past 2^31 bytes as 64 bits?
static void pausePastInt(HTTraQt *app)
{
    app->initOptions();
    cOptions::prOptions["MaxWait"] = qlonglong(4000000000LL);
    OptionsDialog d(app);
    QLineEdit *pause = d.findChild<QLineEdit *>("editPause");
    expect(pause->text() == "4000000000", "a saved pause of 4000000000 shows whole", pause->text());
    pause->clear();
    d.getFromGUI();
    expect(cOptions::prOptions["MaxWait"].typeId() == QMetaType::LongLong && cOptions::prOptions["MaxWait"].toLongLong() == -1,
           "a cleared pause is unset", cOptions::prOptions["MaxWait"].toString());
}


// Does the cookies file browser offer WinHTTrack's filters?
static void cookiesFilter(HTTraQt *app)
{
    OptionsDialog d(app);
    QStringList filters;
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &closer, [&filters] {
        if (QFileDialog *f = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
            filters = f->nameFilters();
            f->reject();
        }
    });
    closer.start(20);
    d.findChild<QToolButton *>("browseCookiesFile")->click();
    expect(filters == QStringList{"Cookies file (cookies.txt *.txt)", "All files (*)"}, "the cookies file browser offers WinHTTrack's filters", filters.join(" | "));
}


// Do the Flow Control and Limits lists offer WinHTTrack's presets?
static void presetLists(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    const QList<QPair<const char *, QStringList> > want = {
        {"labelConn", {"", "1", "2", "3", "4", "5", "6", "7", "8"}},
        {"labelTimeout", {"", "1", "3", "6", "30", "60", "300", "600", "1200"}},
        {"labelRetries", {"", "0", "1", "2", "3"}},
        {"comboMaxDep", {"", "0", "1", "2", "3", "4", "5", "10", "20"}},
        {"comboMaxExtDep", {"", "0", "1", "2", "3"}},
        {"comboMaxTime", {"", "180", "360", "720", "1800", "3600", "7200"}},
        {"comboMaxConn", {"", "0.017", "0.1", "1", "2", "5", "10"}},
        {"comboMaxLinks", {"", "100000", "200000", "500000", "1000000", "5000000", "10000000"}},
    };

    for (const auto &w : want) {
        const QComboBox *box = d.findChild<QComboBox *>(w.first);
        QStringList items;

        for (int i = 0; box != nullptr && i < box->count(); i++) {
            items << box->itemText(i);
        }

        expect(items == w.second, QString("%1 offers WinHTTrack's presets").arg(w.first), items.join(','));
    }
}


// Does text that is no number leave a number box unset, while a list box still saves its choice?
static void unparsedNumber(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    d.findChild<QComboBox *>("comboMaxDep")->setEditText("abc");
    d.findChild<QComboBox *>("label1047")->setCurrentIndex(2);
    d.getFromGUI();
    expect(cOptions::prOptions["Depth"].toInt() == -1, "a depth of abc is unset", cOptions::prOptions["Depth"].toString());
    expect(cOptions::prOptions["Travel"].toInt() == 2, "the travel mode saves its index", cOptions::prOptions["Travel"].toString());
}


// Does the Connections box take a count typed key by key, and refuse anything else?
static void connectionsField(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    d.show();
    d.activateWindow();
    QComboBox *conn = d.findChild<QComboBox *>("labelConn");
    QLineEdit *edit = conn->lineEdit();
    expect(edit != nullptr && conn->completer() == nullptr, "Connections is typed in, with no completion");

    if (edit == nullptr) {
        return;
    }

    for (const char *bad : {"0", "abc"}) {
        QString s(bad);
        int pos = s.size();
        expect(edit->validator() && edit->validator()->validate(s, pos) == QValidator::Invalid, "Connections refuses", bad);
    }

    type(edit, "32");
    expect(conn->currentText() == "32", "Connections takes 32", conn->currentText());
    d.getFromGUI();
    expect(cOptions::prOptions["Sockets"].toInt() == 32, "OK saves 32 connections", cOptions::prOptions["Sockets"].toString());
}


// The scan-rule builder works as WinHTTrack's Add Scan Rule dialog.
static void ruleBuilder(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    QComboBox *type = d.findChild<QComboBox *>("comboBox2008");
    QLineEdit *keyword = d.findChild<QLineEdit *>("lineEdit356");
    QLabel *example = d.findChild<QLabel *>("labelExample");
    QTextEdit *box = d.findChild<QTextEdit *>("scanList");

    expect(example && example->text() == "Example: gif\nWill match all GIF files", "the example for the first criterion",
           example ? example->text() : "no label");
    type->setCurrentIndex(1);
    expect(example && example->text().contains("'blue'"), "the example follows the criterion", example ? example->text() : "");
    type->setCurrentIndex(10);
    expect(!keyword->isEnabled(), "All links takes no keyword");
    expect(example && example->text() == "Example: All links will match", "the All links example", example ? example->text() : "");
    type->setCurrentIndex(0);
    expect(keyword->isEnabled(), "other criteria take a keyword");

    QStringList boxes;
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &closer, [&boxes] {
        if (QMessageBox *mb = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << mb->text();
            mb->accept();
        }
    });
    closer.start(20);
    QLabel *error = d.findChild<QLabel *>("labelRuleError");
    const QString ask = cTranslator::translate(_RULE_KEYWORDS);
    auto shown = [error]() {
        return error != nullptr && !error->isHidden() ? error->text() : QString();
    };
    expect(shown().isEmpty(), "no rule error at first", shown());
    box->setPlainText("-*.zip");
    keyword->setText("");
    d.findChild<QPushButton *>("label1094")->click();
    expect(shown() == ask && keyword->accessibleDescription() == ask, "an empty keyword asks for one under the field", shown());
    expect(box->toPlainText() == "-*.zip", "an empty keyword adds no rule", box->toPlainText());
    QTest::keyClicks(keyword, ",");
    expect(shown().isEmpty() && keyword->accessibleDescription().isEmpty(), "typing hides the rule error", shown());
    d.findChild<QPushButton *>("label1094")->click();
    expect(shown() == ask, "a keyword with no word asks for one", shown());
    expect(box->toPlainText() == "-*.zip", "a keyword with no word adds no rule", box->toPlainText());
    type->setCurrentIndex(1);
    expect(shown().isEmpty(), "another criterion hides the rule error", shown());
    expect(boxes.isEmpty(), "a wrong rule opens no message box", boxes.join(" | "));

    type->setCurrentIndex(10);
    keyword->setText("");
    d.findChild<QPushButton *>("label1094")->click();
    expect(box->toPlainText().endsWith("+*"), "Include with All links adds +*", box->toPlainText());
    closer.stop();
}


// The preset boxes use WinHTTrack's lists, so its rule sets tick them.
static void rulePresets(HTTraQt *app)
{
    app->initOptions();
    OptionsDialog d(app);
    QWidget *page = d.findChild<QWidget *>("rulezForm"); // the Links page has a label1023 too
    QTextEdit *box = page->findChild<QTextEdit *>("scanList");
    const struct {
        const char *name, *rules;
    } presets[] = {
        {"label1021_3", "+*.gif +*.jpg +*.jpeg +*.png +*.tif +*.bmp"},
        {"label1022_2", "+*.zip +*.tar +*.tgz +*.gz +*.rar +*.z +*.exe"},
        {"label1023", "+*.mov +*.mpg +*.mpeg +*.avi +*.asf +*.mp3 +*.mp2 +*.rm +*.wav +*.vob +*.qt +*.vid +*.ac3 +*.wma +*.wmv"},
    };

    for (const auto &p : presets) {
        QCheckBox *check = page->findChild<QCheckBox *>(p.name);
        box->setPlainText(p.rules);
        expect(check && check->isChecked(), QString("WinHTTrack's rules tick ") + p.name);
        box->setPlainText("");
        check->click();
        expect(box->toPlainText() == p.rules, QString("ticking ") + p.name + " adds WinHTTrack's rules", box->toPlainText());
    }

    expect(page->findChild<QCheckBox *>("label1023_2") == nullptr, "no Documents box, as in WinHTTrack");
}


// Do the MIME rows offer WinHTTrack's presets in the right column, take typed text, and save it under the right key?
static void mimePresets(HTTraQt *app)
{
    const QStringList extensions = {"", "php", "cgi", "asp", "php3", "php4", "php2", "jsp", "pl", "cfm", "php,php3,asp", "asp,exe", "pl,cgi", "php3,php,php4,php2,cgi,asp,jsp,pl,cfm"};
    const QStringList mimeTypes = {"", "text/html", "text/text", "image/gif", "image/jpeg", "image/png", "application/x-zip", "application/x-tar.gz", "application/x-rar", "application/x-mp3", "application/x-mov", "application/octet-stream"};
    const auto items = [](QComboBox *box) {
        QStringList list;
        for (int i = 0; box && i < box->count(); i++) {
            list << box->itemText(i);
        }
        return list;
    };

    app->initOptions();
    cOptions::prOptions["MIMEDefsExt2"] = "php";
    cOptions::prOptions["MIMEDefsMime2"] = "image/png";
    OptionsDialog d(app);
    d.show();
    d.activateWindow();
    QApplication::processEvents();
    for (int i = 1; i <= 8; i++) {
        QComboBox *ext = d.findChild<QComboBox *>(QString("ident0%1").arg(i));
        QComboBox *mime = d.findChild<QComboBox *>(QString("mime0%1").arg(i));
        const QString row = QString("MIME row %1").arg(i);
        expect(items(ext) == extensions, row + " file types", items(ext).join(" "));
        expect(items(mime) == mimeTypes, row + " MIME types", items(mime).join(" "));
        expect(ext && ext->isEditable() && mime && mime->isEditable(), row + " takes typed text");
    }

    QComboBox *ext3 = d.findChild<QComboBox *>("ident03");
    QComboBox *mime3 = d.findChild<QComboBox *>("mime03");
    if (ext3 && mime3 && ext3->lineEdit() && mime3->lineEdit()) {
        ext3->setFocus();
        type(ext3->lineEdit(), "js");
        mime3->setFocus();
        type(mime3->lineEdit(), "image/g");
    }
    d.getFromGUI();
    expect(cOptions::prOptions["MIMEDefsExt3"].toString() == "js", "typed file type is not completed", cOptions::prOptions["MIMEDefsExt3"].toString());
    expect(cOptions::prOptions["MIMEDefsMime3"].toString() == "image/g", "typed MIME type is not completed", cOptions::prOptions["MIMEDefsMime3"].toString());
    expect(cOptions::prOptions["MIMEDefsExt2"].toString() == "php" && cOptions::prOptions["MIMEDefsMime2"].toString() == "image/png", "saved row keeps its columns");
    expect(cOptions::prOptions["MIMEDefsExt1"].toString().isEmpty() && cOptions::prOptions["MIMEDefsMime1"].toString().isEmpty(), "empty row stays empty");
}

// Each page needs its own guide section for Help.
static void helpTopicPerTab()
{
    for (int tab = 0; tab < OPTION_SITES; ++tab) {
        expect(!optionsHelpTopic(tab).isEmpty(), "a guide section for tab " + QString::number(tab));
    }

    expect(optionsHelpTopic(OPTION_SITES).isEmpty(), "no guide section past the last tab");
}

// Clicks page @p n in @p list, as a mouse does.
static void clickPage(QListWidget *list, int n)
{
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, list->visualItemRect(list->item(n)).center());
    QCoreApplication::processEvents();
}

// Do the pages follow WinHTTrack's order, each with its own page and guide section, opening on Proxy?
static void tabOrder(HTTraQt *app)
{
    OptionsDialog d(app);
    QListWidget *list = d.findChild<QListWidget *>("pageList");
    const struct {
        int header;
        const char *form, *topic;
    } want[] = {{_PROXY, "proxyForm", "opt-proxy"}, {_SCANRULEZ, "rulezForm", "opt-scan-rules"}, {_LIMITS, "limitsForm", "opt-limits"},
        {_FLOWCONTROL, "flowForm", "opt-flow-control"}, {_LINKS, "linksForm", "opt-links"}, {_BUILD, "buildForm", "opt-build"},
        {_SPIDER, "spiderForm", "opt-spider"}, {_MIMETYPES, "mimeForm", "opt-mime-types"}, {_BROWSERID, "browserForm", "opt-browser-id"},
        {_LOGINDEX, "logForm", "opt-log-index-cache"}, {_EXPERTS, "expertsForm", "opt-experts-only"}
    };
    static_assert(std::size(want) == OPTION_SITES, "one entry per tab");
    expect(list->currentRow() == 0, "the dialog opens on the first page");

    for (int i = 0; i < OPTION_SITES; i++) {
        list->setCurrentRow(i);
        expect(list->item(i)->text() == cTranslator::translate(want[i].header) && d.findChild<QWidget *>(want[i].form)->isVisibleTo(&d)
               && optionsHelpTopic(i) == want[i].topic, QString("page %1 is %2").arg(i).arg(want[i].form), list->item(i)->text());
    }
}

// Does the page list switch pages, and keep the dialog's size?
static void pageList(HTTraQt *app)
{
    userSettings().remove("sizeSettings");
    OptionsDialog d(app);
    d.show();
    QCoreApplication::processEvents();
    QListWidget *list = d.findChild<QListWidget *>("pageList");
    QStackedWidget *stack = d.findChild<QStackedWidget *>("pageStack");
    expect(list != nullptr && list->isVisible() && list->count() == OPTION_SITES, "a list on the side names every page");
    expect(list->geometry().right() < stack->mapTo(&d, QPoint()).x(), "the list sits left of the pages");
    expect(d.findChildren<QTabBar *>().isEmpty(), "no tab bar is left");
    QCoreApplication::processEvents();
    const QSize start = d.size();

    for (int i = OPTION_SITES - 1; i >= 0; i--) {
        clickPage(list, i);
        expect(list->currentRow() == i && stack->currentIndex() == i, QString("a click on %1 shows its page").arg(list->item(i)->text()));
        expect(d.size() == start, QString("the dialog keeps its size on %1").arg(list->item(i)->text()),
               QString("%1x%2 != %3x%4").arg(d.width()).arg(d.height()).arg(start.width()).arg(start.height()));
    }

}

// Does the options dialog, with no saved place, open where Qt places a dialog of its size, rather than at a fixed point?
static void optionsCentred(HTTraQt *app)
{
    QPoint saved;
    userSettings().remove("posSettings");
    app->show();
    QCoreApplication::processEvents();
    {
        OptionsDialog d(app);
        d.show();
        QCoreApplication::processEvents();
        QDialog qtPlaced(app);
        qtPlaced.resize(d.size());
        qtPlaced.show();
        QCoreApplication::processEvents();
        const QPoint off = d.pos() - qtPlaced.pos();
        expect(qAbs(off.x()) <= 4 && qAbs(off.y()) <= 4, "with no saved place, Qt places the options dialog",
               QString("%1,%2 != %3,%4").arg(d.x()).arg(d.y()).arg(qtPlaced.x()).arg(qtPlaced.y()));
        // Qt keeps a large dialog on the screen, so the saved place must leave room for it.
        const QRect screen = d.screen()->availableGeometry();
        saved = screen.topLeft() + QPoint(qBound(0, screen.width() - d.frameGeometry().width(), 40),
                                          qBound(0, screen.height() - d.frameGeometry().height(), 60));
        d.move(saved);
    }
    {
        OptionsDialog d(app);
        d.show();
        QCoreApplication::processEvents();
        expect(d.pos() == saved, "the options open where they were closed", QString("%1,%2 != %3,%4").arg(d.x()).arg(d.y()).arg(saved.x()).arg(saved.y()));
    }
    userSettings().remove("posSettings");
    app->hide();
}

// During a mirror, does one line say why a page is grey, on the greyed pages only, without moving the pages?
static void lockedLine(HTTraQt *app)
{
    {
        OptionsDialog d(app);
        d.show();
        QCoreApplication::processEvents();

        for (int i = 0; i < OPTION_SITES; i++) {
            d.pageList->setCurrentRow(i);
            expect(!d.findChild<QLabel *>("labelLocked")->isVisible(), QString("with no mirror, page %1 has no locked line").arg(i));
        }
    }

    app->engine.newOpt(); // as during a mirror
    {
        OptionsDialog d(app);
        d.show();
        QCoreApplication::processEvents();
        QLabel *line = d.findChild<QLabel *>("labelLocked");
        const QPoint top = d.pageStack->mapTo(&d, QPoint());
        int shown = 0;

        for (int i = 0; i < OPTION_SITES; i++) {
            d.pageList->setCurrentRow(i);
            QCoreApplication::processEvents();
            QWidget *page = d.pageStack->currentWidget();
            const QList<QWidget *> inputs = page->findChildren<QWidget *>();
            const bool grey = std::any_of(inputs.cbegin(), inputs.cend(), [page](const QWidget * w) {
                return (w->focusPolicy() & Qt::TabFocus) != 0 && !w->isEnabledTo(page);
            });
            expect(line->isVisible() == grey, QString("the locked line shows on page %1 exactly when it has a grey input").arg(i));
            expect(d.pageStack->mapTo(&d, QPoint()) == top, QString("the line does not move page %1").arg(i));
            shown += line->isVisible() ? 1 : 0;
        }

        expect(shown == OPTION_SITES - 1, "every page but Scan Rules has the locked line", QString::number(shown));
        expect(line->text() == cTranslator::translate(_OPTIONS_LOCKED) && line->geometry().bottom() < top.y(), "the line says why, above the pages");
    }
    app->engine.freeOpt();
}

// Do the dialogs use a button box, so the platform orders all buttons but Help, with no stretched button?
static void buttonBoxes(HTTraQt *app)
{
    OptionsDialog options(app);
    BuildStringDialog build(app, QString());
    InsertUrlDialog addUrl(app);
    AboutDialog about(app);
    const struct {
        QDialog *dialog;
        QStringList buttons;
    } dialogs[] = {{&options, {"buttonOk", "buttonCancel", "pushDefault"}}, {&build, {"okButton", "pushButton"}},
        {&addUrl, {"label1", "label2"}}, {&about, {"pushButton"}}};

    for (const auto &t : dialogs) {
        t.dialog->show();
        QCoreApplication::processEvents();

        for (const QString &name : t.buttons) {
            QPushButton *b = t.dialog->findChild<QPushButton *>(name);
            QDialogButtonBox *box = b != nullptr ? qobject_cast<QDialogButtonBox *>(b->parentWidget()) : nullptr;
            expect(box != nullptr && box->buttons().size() == t.buttons.size(), QString("%1 is in the button box").arg(name));
            expect(b != nullptr && b->width() <= b->sizeHint().width() + 1, QString("%1 keeps its own width").arg(name));
        }

        t.dialog->hide();
    }

    QDialogButtonBox *box = options.findChild<QDialogButtonBox *>("buttonBox");
    expect(box->buttonRole(options.buttonOk) == QDialogButtonBox::AcceptRole && box->buttonRole(options.buttonCancel) == QDialogButtonBox::RejectRole
           && box->buttonRole(options.pushDefault) == QDialogButtonBox::ResetRole,
           "the options buttons have their roles");
    expect(options.buttonOk->isDefault() && !options.pushDefault->autoDefault(), "OK stays the default button");
}

// Does the Build page put Options alone at the right, with ISO9660 beside DOS names, as WinHTTrack does?
static void buildPageRows(HTTraQt *app)
{
    OptionsDialog d(app);
    d.show();
    d.findChild<QListWidget *>("pageList")->setCurrentRow(5);
    QCoreApplication::processEvents();
    const QRect combo = d.findChild<QWidget *>("label1045")->geometry();
    const QRect button = d.findChild<QWidget *>("label1209")->geometry();
    const QRect dos = d.findChild<QWidget *>("label1030")->geometry();
    const QRect iso = d.findChild<QWidget *>("label1031")->geometry();
    expect(button.top() > combo.bottom() && button.bottom() < dos.top(), "Options has its own row");
    expect(button.right() == combo.right() && button.width() < combo.width() / 2, "Options is small, at the right");
    expect(iso.top() == dos.top() && iso.left() > dos.left(), "ISO9660 names sits beside DOS names");
}

// Which page does tab @p tab show?
static QWidget *pageAt(OptionsDialog &d, int tab)
{
    static const char *names[] = {"proxyForm", "rulezForm", "limitsForm", "flowForm", "linksForm", "buildForm", "spiderForm",
                                  "mimeForm", "browserForm", "logForm", "expertsForm"
                                 };
    return d.findChild<QWidget *>(names[tab]);
}

// Where does the text of @p w end, in @p page coordinates?
static int textRight(QWidget *w, QWidget *page)
{
    // A wrapping label's size hint grows with its minimum width, so measure a label's text.
    const QLabel *label = qobject_cast<QLabel *>(w);
    const int width = label != nullptr ? label->fontMetrics().horizontalAdvance(QString(label->text()).remove('&')) : w->sizeHint().width();
    return w->mapTo(page, QPoint(0, 0)).x() + width;
}

// Do the @p fields of page @p tab start at one x, at most @p gap px after the longest label?
static void fieldsAligned(OptionsDialog &d, int tab, const QStringList &fields, int gap)
{
    d.pageList->setCurrentRow(tab);
    QCoreApplication::processEvents();
    QWidget *page = pageAt(d, tab);
    const QString where = d.pageList->item(tab)->text();
    QStringList at;
    int first = -1;
    bool same = true;
    int labels = 0;

    for (const QString &spec : fields) {
        // "label=field" names a label that is not the field's buddy.
        QWidget *field = page->findChild<QWidget *>(spec.section('=', -1));
        QWidget *label = spec.contains('=') ? page->findChild<QWidget *>(spec.section('=', 0, 0)) : nullptr;

        for (QLabel *l : page->findChildren<QLabel *>()) {
            if (label == nullptr && field != nullptr && l->buddy() == field) {
                label = l;
            }
        }

        if (field == nullptr || label == nullptr) {
            expect(false, where + " has " + spec);
            return;
        }

        const int x = field->mapTo(page, QPoint(0, 0)).x();
        same = same && (first < 0 || x == first);
        first = first < 0 ? x : first;
        at << QString::number(x);
        labels = qMax(labels, textRight(label, page));
    }

    expect(same, where + " fields share one left edge", at.join(' '));
    expect(gap == INT_MAX || first - labels <= gap, where + " fields sit next to the longest label", QString("%1 px").arg(first - labels));
}

// Are the check boxes @p names of page @p tab evenly spaced?
static void evenlySpaced(OptionsDialog &d, int tab, const QStringList &names)
{
    d.pageList->setCurrentRow(tab);
    QCoreApplication::processEvents();
    QStringList steps;
    int previous = -1;
    int low = INT_MAX, high = INT_MIN;

    for (const QString &name : names) {
        const int top = pageAt(d, tab)->findChild<QWidget *>(name)->mapTo(pageAt(d, tab), QPoint(0, 0)).y();

        if (previous >= 0) {
            low = qMin(low, top - previous);
            high = qMax(high, top - previous);
            steps << QString::number(top - previous);
        }

        previous = top;
    }

    expect(high - low <= 1, d.pageList->item(tab)->text() + " check boxes are evenly spaced", steps.join(' '));
}

// Do the option pages line up their fields and space their check boxes evenly, with the three browse buttons alike?
static void optionPageLayout(HTTraQt *app)
{
    OptionsDialog d(app);
    d.show();
    QCoreApplication::processEvents();
    const int gap = 24;

    fieldsAligned(d, 2, {"comboMaxDep", "comboMaxExtDep", "editMaxHtml", "editMaxNHtml", "editMaxSize", "editPause", "comboMaxTime",
                         "comboMaxTransf", "comboMaxConn", "comboMaxLinks"
                        }, gap);
    fieldsAligned(d, 3, {"labelConn", "labelTimeout", "labelRetries", "label1055", "comboIPVersion", "comboMptcp", "editBind",
                         "editPauseFiles", "editMaxRetryAfter"
                        }, gap);
    fieldsAligned(d, 6, {"label1238", "label1033_2", "editHostAlias", "editCookiesFile", "editSitemapUrl"}, gap);
    fieldsAligned(d, 8, {"editFromEmail", "editAcceptLanguage", "editDefaultReferer"}, gap);
    fieldsAligned(d, 9, {"editWarcFile", "editWarcMaxSize", "checkLogFiles=comboLogType", "editSingleFileMax"}, gap);
    // WinHTTrack gives the proxy labels a wide column of their own.
    fieldsAligned(d, 0, {"editProxy", "editPort", "comboProxyType"}, INT_MAX);

    d.pageList->setCurrentRow(2);
    QCoreApplication::processEvents();
    bool line = false;

    for (QFrame *f : pageAt(d, 2)->findChildren<QFrame *>()) {
        line = line || (f->isVisible() && f->frameShape() == QFrame::HLine);
    }

    expect(!line, "Limits has no separator line");

    d.pageList->setCurrentRow(3);
    QCoreApplication::processEvents();
    const int width = d.findChild<QWidget *>("labelRetries")->width();
    expect(d.findChild<QWidget *>("editPauseFiles")->width() == width && d.findChild<QWidget *>("editMaxRetryAfter")->width() == width,
           "the Flow Control number fields are as wide as the fields above");
    bool unit = false;

    for (QLabel *l : pageAt(d, 3)->findChildren<QLabel *>()) {
        unit = unit || (l->isVisible() && l->text() == "B/s");
    }

    expect(!unit, "Flow Control names the transfer rate unit once");

    evenlySpaced(d, 4, {"label1023", "label1022", "label1021", "label1024", "checkUtf8Links", "checkKeepWww", "checkKeepSlashes",
                        "checkKeepQueryOrder"
                       });
    evenlySpaced(d, 5, {"label1030", "checkCleanUrls", "checkKeepExtension"});
    evenlySpaced(d, 5, {"label1034", "label1035", "label1037", "label1038"});

    d.pageList->setCurrentRow(6);
    QCoreApplication::processEvents();
    QAbstractButton *spider = d.findChild<QAbstractButton *>("browseCookiesFile");
    const QList<QAbstractButton *> browse = {app->widgets[1]->findChild<QAbstractButton *>("label1228"),
                                             app->widgets[2]->findChild<QAbstractButton *>("label12"), spider
                                            };

    for (QAbstractButton *b : browse) {
        expect(b->text() == "..." && b->sizeHint() == spider->sizeHint() && !(b->sizePolicy().horizontalPolicy() & QSizePolicy::GrowFlag),
               b->objectName() + " shows \"...\" at the size of the others", b->text() + " " + QString::number(b->sizeHint().width()));
    }

    expect(spider->width() == spider->sizeHint().width(), "the browse button keeps its natural width", QString::number(spider->width()));
}

// Does each grouped page show its group boxes in order, titled from the catalog, each holding its inputs top to bottom?
static void optionGroups(HTTraQt *app)
{
    const struct {
        int tab;
        const char *name, *title;
        QStringList inputs;
    } groups[] = {
        {9, "groupCache", "Cache", {"checkStoreAll", "checkNoRecatch"}},
        {9, "groupWebArchives", "Web archives", {"checkWarc", "editWarcFile", "checkWarcCdx", "checkWacz", "editWarcMaxSize", "checkMailIndex", "checkSingleFile", "editSingleFileMax"}},
        {9, "groupIndexes", "Indexes", {"checkBuildTopIndex", "checkMakeIndex", "checkMakeWordbase"}},
        {9, "groupLog", "Log", {"checkLogFiles", "comboLogType", "checkChanges", "checkManifest", "checkEvents"}},
        {3, "groupConnections", "Connections", {"labelConn", "label1033", "comboIPVersion", "comboMptcp", "editBind"}},
        {3, "groupTimeouts", "Timeouts and retries", {"labelTimeout", "label1031_2", "labelRetries", "editMaxRetryAfter"}},
        {3, "groupSpeed", "Speed", {"label1055", "label1032", "editPauseFiles"}},
        {3, "groupFlowRequests", "Requests", {"checkCheckCert", "checkNoCompression"}},
        {6, "groupFindingLinks", "Finding links", {"label1238", "label1239", "label1033_2", "checkSitemap", "editSitemapUrl"}},
        {6, "groupCookies", "Cookies", {"label1237", "editCookiesFile", "browseCookiesFile"}},
        {6, "groupSpiderRequests", "Requests", {"label1241", "label1240", "label1242", "label1243", "editHostAlias"}},
        {5, "groupFileNames", "File names and folders", {"label1045", "label1209", "label1030", "label1031", "checkCleanUrls", "checkKeepExtension"}},
        {5, "groupPageContent", "Page content", {"label1034", "label1035", "label1037", "label1038"}},
        {5, "groupUpdates", "Updates", {"label1036"}},
    };
    QByteArray body = "LANGUAGE_NAME\r\nTest\r\n";

    for (const auto &g : groups) {
        body += QByteArray(g.title) + "\r\n=" + g.title + "\r\n";
    }

    body += "Delete local files that were removed from the site\r\n=purge\r\n";
    body += "On an update, delete the local copies of files that the site no longer has\r\n=purgeTip\r\n";
    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly) && catalog.write(body) > 0, "write a catalog");
    catalog.close();
    cTranslator tr;
    tr.loadTranslation(catalog.fileName());
    {
        OptionsDialog d(app);
        d.show();

        for (int tab : {9, 3, 6, 5}) {
            d.pageList->setCurrentRow(tab);
            QCoreApplication::processEvents();
            QWidget *page = pageAt(d, tab);
            QStringList want, got;

            for (const auto &g : groups) {
                if (g.tab == tab) {
                    want << g.name;
                }
            }

            for (const QGroupBox *box : page->findChildren<QGroupBox *>(QString(), Qt::FindDirectChildrenOnly)) {
                got << box->objectName();
            }

            expect(got == want, page->objectName() + " shows its groups in order", got.join(' '));
            QStringList loose;

            for (QWidget *w : page->findChildren<QWidget *>()) {
                const bool input = w->inherits("QAbstractButton") || w->inherits("QComboBox") || w->inherits("QLineEdit") || w->inherits("QPlainTextEdit");

                if (input && !w->objectName().isEmpty() && qobject_cast<QGroupBox *>(w->parentWidget()) == nullptr) {
                    loose << w->objectName();
                }
            }

            expect(loose.isEmpty(), page->objectName() + " has no input outside a group", loose.join(' '));
        }

        for (const auto &g : groups) {
            d.pageList->setCurrentRow(g.tab);
            QCoreApplication::processEvents();
            QWidget *page = pageAt(d, g.tab);
            const QGroupBox *box = page->findChild<QGroupBox *>(g.name);
            expect(box != nullptr && box->title() == QString("=") + g.title, QString(g.name) + " is titled from the key \"" + g.title + "\"",
                   box != nullptr ? box->title() : "missing");
            int previous = -1;
            QStringList wrong;
            QStringList offRow;

            for (const QString &name : g.inputs) {
                QWidget *w = page->findChild<QWidget *>(name);
                const int y = w != nullptr ? w->mapTo(page, w->rect().center()).y() : 0;

                // A field and its browse button share a row, but Fedora's Qt centres them a few pixels apart.
                if (box == nullptr || w == nullptr || !box->isAncestorOf(w) || y < previous - 3) {
                    wrong << name;
                }

                previous = qMax(previous, y);

                for (const QLabel *label : page->findChildren<QLabel *>()) {
                    const QPoint at = label->mapTo(page, label->rect().center());
                    // A label above its field, as in a vertical layout, is not on a row.
                    const bool beside = w != nullptr && label->mapTo(page, label->rect().topRight()).x() < w->mapTo(page, QPoint(0, 0)).x();

                    if (beside && label->buddy() == w && qAbs(at.y() - y) > 2) {
                        offRow << label->objectName();
                    }
                }
            }

            expect(wrong.isEmpty(), QString(g.name) + " holds its inputs top to bottom", wrong.join(' '));
            expect(offRow.isEmpty(), QString(g.name) + " puts each label on its field's row", offRow.join(' '));
        }

        const QCheckBox *purge = d.findChild<QCheckBox *>("label1036");
        expect(noAlt(purge->text()) == "=purge" && purge->toolTip() == "=purgeTip", "the purge box and its tooltip come from the catalog",
               purge->text() + " / " + purge->toolTip());
    }
    tr.loadTranslation(QString()); // back to English

    OptionsDialog d(app);
    d.show();
    d.pageList->setCurrentRow(9);
    QCoreApplication::processEvents();
    const QRect warc = d.findChild<QWidget *>("checkWarc")->geometry();
    const QRect cdx = d.findChild<QWidget *>("checkWarcCdx")->geometry();
    const QRect wacz = d.findChild<QWidget *>("checkWacz")->geometry();
    expect(cdx.top() == wacz.top() && cdx.left() - warc.left() >= 16 && wacz.left() > cdx.right(), "CDXJ and WACZ sit side by side, indented under WARC");

    QStringList tabOrder;
    QWidget *page = d.findChild<QWidget *>("logForm");

    for (QWidget *w = page->nextInFocusChain(); w != page; w = w->nextInFocusChain()) {
        if (page->isAncestorOf(w) && (w->focusPolicy() & Qt::TabFocus)) {
            tabOrder << w->objectName();
        }
    }

    expect(tabOrder.mid(tabOrder.size() - 3) == QStringList({"checkChanges", "checkManifest", "checkEvents"}),
           "Tab reaches Manifest and Events last", tabOrder.join(' '));
}

// Does every list combo show and save the key's default when the saved row does not exist, as WinHTTrack does?
static void listOutOfRange(HTTraQt *app)
{
    app->initOptions();
    const QMap<QString, QVariant> defaults = cOptions::prOptions;
    QStringList keys;
    {
        OptionsDialog probe(app);

        for (const trWidgets &t : probe._tabTextInfos) {
            // setToGUI() sets an Int combo with no empty row by its row index.
            if (t.wtype == COMBOBOX && ((QComboBox *)t.wg)->findText("") == -1 && t.value.typeId() == QMetaType::Int) {
                keys << t.idString;
            }
        }
    }
    expect(keys.contains("Build") && keys.contains("ProxyType") && keys.contains("PrimaryScan"), "list combos found", keys.join(" "));

    for (int bad : {999, -5}) {
        app->initOptions();

        for (const QString &k : keys) {
            cOptions::prOptions[k] = bad;
        }

        cOptions::prOptions["BuildString"] = "%n.%t";
        OptionsDialog d(app);
        QStringList wrong;

        if (cOptions::prOptions["BuildString"] != "%n.%t") {
            wrong << "BuildString=" + cOptions::prOptions["BuildString"].toString();
        }

        for (const trWidgets &t : d._tabTextInfos) {
            if (keys.contains(t.idString) && ((QComboBox *)t.wg)->currentIndex() != defaults[t.idString].toInt()) {
                wrong << t.idString;
            }
        }

        d.getFromGUI();

        for (const QString &k : keys) {
            if (cOptions::prOptions[k] != defaults[k]) {
                wrong << k + "=" + cOptions::prOptions[k].toString();
            }
        }

        expect(wrong.isEmpty(), QString("saved row %1 falls back to the default").arg(bad), wrong.join(" "));
    }
}

// Does the Accept headers dialog's Help button open the guide at its section?
static void acceptHelp(HTTraQt *app)
{
    QTemporaryDir base;
    expect(writeText(base.path() + "/guide.html") && writeText(base.path() + "/index.html"), "guide", base.path());
    const QStringList savedDirs = app->helpDirs;
    app->helpDirs = QStringList{base.path()};
    app->initOptions();
    OptionsDialog d(app);
    QTextBrowser desktop;
    QDesktopServices::setUrlHandler("file", &desktop, "setSource");
    QTimer::singleShot(0, app, [] {
        if (QDialog *box = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            if (QPushButton *help = box->findChild<QPushButton *>("buttonHelp")) {
                help->click();
            }

            box->reject();
        }
    });
    d.findChild<QPushButton *>("buttonAcceptHeaders")->click();
    expect(desktop.source().fileName() == "guide.html" && desktop.source().fragment() == "qt/opt-accept-headers",
           "Help opens the Accept headers section", desktop.source().toString());
    d.buttonHelp->click();
    QDesktopServices::unsetUrlHandler("file");
    app->helpDirs = savedDirs;
    expect(desktop.source().fileName() == "guide.html" && desktop.source().fragment() == "qt/opt-proxy",
           "the options Help button opens the proxy section", desktop.source().toString());
}

// Is Help the last button, by place and by Tab, in every platform's button order (WCAG 3.2.6)?
static void helpLast(HTTraQt *app)
{
    // Indexed by the button-layout style sheet value.
    const struct {
        const char *name;
        bool okFirst;
    } layouts[] = {{"Windows", true}, {"macOS", false}, {"KDE", true}, {"GNOME", false}};

    for (int layout = 0; layout < 4; layout++) {
        OptionsDialog options(app);
        AcceptDialog accept(app, {}, QUrl());

        for (QDialog *d : std::initializer_list<QDialog *> {&options, &accept}) {
            const QString where = QString("%1, %2 layout").arg(d->metaObject()->className(), layouts[layout].name);
            d->setStyleSheet(QString("QDialogButtonBox { button-layout: %1 }").arg(layout));
            d->show();
            QCoreApplication::processEvents();
            QPushButton *help = d->findChild<QPushButton *>("buttonHelp");
            QDialogButtonBox *box = d->findChild<QDialogButtonBox *>();
            expect(help != nullptr && box != nullptr && help->parentWidget() != box, "Help is outside the button box", where);
            QList<QAbstractButton *> buttons = box->buttons();
            std::sort(buttons.begin(), buttons.end(), [](const QAbstractButton * a, const QAbstractButton * b) {
                return a->mapToGlobal(QPoint()).x() < b->mapToGlobal(QPoint()).x();
            });
            const bool okFirst = buttons.indexOf(box->button(QDialogButtonBox::Ok)) < buttons.indexOf(box->button(QDialogButtonBox::Cancel));
            expect(okFirst == layouts[layout].okFirst, "the box takes the platform order", where);
            expect(buttons.last()->mapToGlobal(QPoint()).x() < help->mapToGlobal(QPoint()).x(), "Help is right of every other button", where);
            buttons.last()->setFocus(Qt::TabFocusReason);
            QTest::keyClick(buttons.last(), Qt::Key_Tab);
            expect(QApplication::focusWidget() == help, "Tab goes from the last box button to Help", where);

            if (d == &accept) {
                QSignalSpy pressed(help, &QPushButton::clicked);
                QTest::keyClick(help, Qt::Key_Return);
                expect(pressed.count() == 1 && accept.isVisible(), "Enter on Help presses Help, not OK", where);
            }

            d->hide();
        }
    }
}

// Do the option labels use the engine keys WinHTTrack shows, rather than the tooltip keys?
static void labelKeys(HTTraQt *app)
{
    const QList<QPair<const char *, const char *> > want = {{"label1141", "Max Depth"}, {"label1143", "Maximum external depth:"}, {"label1206", "Site size limit"},
        {"label1031_2", "Abandon host if error"}, {"label1032", "Abandon host if too slow"}, {"label1202_2", "Minimum transfer rate (B/s)"},
        {"labelHide", "Hide password"}, {"groupLogin", "Authentication (only if needed)"}, {"label1029", "Use a cache for updates"},
        {"label1196", "Identity"}, {"label1256", "Spider:"}
    };
    const char *debugTip = "Record every request and response header, including logins and cookies";
    QByteArray body = "LANGUAGE_NAME\r\nTest\r\n" + QByteArray(debugTip) + "\r\n=debugTip\r\n";

    for (const QPair<const char *, const char *> &w : want) {
        body += QByteArray(w.second) + "\r\n=" + w.first + "\r\n";
    }

    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly) && catalog.write(body) > 0, "write a catalog");
    catalog.close();
    cTranslator tr;
    tr.loadTranslation(catalog.fileName());
    {
        OptionsDialog d(app);

        for (const QPair<const char *, const char *> &w : want) {
            QWidget *x = d.findChild<QWidget *>(w.first);
            QString text = x == nullptr ? "missing" : qobject_cast<QGroupBox *>(x) ? qobject_cast<QGroupBox *>(x)->title()
                           : qobject_cast<QLabel *>(x) ? qobject_cast<QLabel *>(x)->text() : x->property("text").toString();
            const QLabel *label = qobject_cast<QLabel *>(x);
            const QString colon = label != nullptr && label->buddy() != nullptr ? ":" : "";
            expect(noAlt(text) == QString("=") + w.first + colon, QString(w.first) + " uses the key \"" + w.second + "\"", text);
        }

        const QString tip = d.findChild<QWidget *>("label1021_2")->toolTip();
        expect(tip == "=debugTip", QString("the debug mode tooltip uses the key \"") + debugTip + "\"", tip);
    }
    tr.loadTranslation(QString()); // back to English
}

// Does a label before a field end with one colon in every catalog, and a note keep its text?
static void fieldLabelColons(HTTraQt *app)
{
    const QList<QPair<const char *, const char *> > want = {{"Retries", "Again!"}, {"Pause after downloading..", "Wait..."},
        {"Proxy address:", "Address :"}, {"Login", "User"}, {"Max time", "Time…"}, {"Max Depth", "Depth："},
        {"These options should be modified only exceptionally", "Note."}
    };
    QByteArray body = "LANGUAGE_NAME\r\nTest\r\n";

    for (const QPair<const char *, const char *> &w : want) {
        body += QByteArray(w.first) + "\r\n" + w.second + "\r\n";
    }

    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly) && catalog.write(body) > 0, "write a catalog");
    catalog.close();
    cTranslator tr;

    for (const QString &file : {QString(), catalog.fileName()}) {
        tr.loadTranslation(file);
        OptionsDialog d(app);

        for (const QLabel *label : d.findChildren<QLabel *>()) {
            const QString text = noAlt(label->text());

            if (label->buddy() != nullptr) {
                const int colon = text.indexOf(QRegularExpression("[:\uFF1A]"));
                const QChar before = text.size() > 1 ? text.at(text.size() - 2) : QChar('.');
                expect(colon >= 0 && (colon < text.size() - 1 || !QString(".!:\u2026\u3002\uFF01\uFF1A").contains(before)),
                       label->objectName() + " ends with one colon", text);
            }
        }

        if (file.isEmpty()) {
            const QLabel *rewrite = d.findChild<QLabel *>("label1202");
            expect(rewrite != nullptr && noAlt(rewrite->text()) == d.translate(_REWRITE_LINKS), "a label with a colon inside keeps its text");
            continue;
        }

        const QList<QPair<const char *, const char *> > shown = {{"label1203", "Again:"}, {"label1210", "Wait:"},
            {"labelProxy", "Address :"}, {"labelLogin", "User:"}, {"label1207", "Time:"},
            {"label1141", "Depth："}, {"label1257", "Note."}
        };

        for (const QPair<const char *, const char *> &w : shown) {
            const QLabel *label = d.findChild<QLabel *>(w.first);
            const QString text = label == nullptr ? "missing" : noAlt(label->text());
            expect(text == w.second, QString(w.first) + " shows \"" + w.second + "\"", text);
        }
    }

    tr.loadTranslation(QString()); // back to English
}

// Do reads of an unknown key, and opening the dialog, leave the options map as it was?
static void unknownKeysNotAdded(HTTraQt *app)
{
    cOptions::prOptions.clear(); // earlier dialogs may have added the key ""
    app->initOptions();
    const int before = cOptions::prOptions.size();
    double d = 0;
    QString s;
    app->SetProfile("NoSuchKey1", 1.5);
    app->SetProfile("NoSuchKey2", 1);
    app->SetProfile("NoSuchKey3", QString("x"));
    app->GetProfile("NoSuchKey4", s);
    expect(!app->GetProfile("NoSuchKey5").isValid(), "an unknown key reads as invalid");
    app->GetProfile("NoSuchKey6", d);
    expect(d == -1.0, "an unknown double key reads as -1", QString::number(d));
    expect(cOptions::prOptions.size() == before, "unknown keys are not added", QStringList(cOptions::prOptions.keys()).join(' '));
    {
        OptionsDialog dialog(app);
        dialog.getFromGUI();
    }
    expect(cOptions::prOptions.size() == before, "the dialog adds no key", QString::number(cOptions::prOptions.size() - before));
}

// Does every dialog row name a profile key, and does the dialog keep each value's type?
static void dialogKeysKnown(HTTraQt *app)
{
    OptionsDialog dialog(app);

    for (const trWidgets &w : dialog._tabTextInfos) {
        expect(w.idString.isEmpty() || optionSpec(w.idString) != nullptr, "a dialog row names a known key", w.idString);
    }

    dialog.getFromGUI();

    for (const OptionSpec &o : optionSpecs()) {
        expect(cOptions::prOptions.value(o.key).typeId() == o.def.typeId(), "the dialog keeps the option's type", o.key);
    }
}


int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir lastBase; // settings left by an older version that saved the last project
    QDir().mkpath(lastBase.path() + "/foo/hts-cache");
    userSettings().setValue("WorkDir", lastBase.path());
    userSettings().setValue("LASTPROJ", "foo");
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->windowStarter = fakeStart; // a real start would run this test again
    emptyNameAtStart(app);

    app->initOptions();
    expect(cOptions::prOptions["BrowserID"].toString() == HTS_DEFAULT_USER_AGENT, "new project agent", cOptions::prOptions["BrowserID"].toString());
    roundTrip(app, "Other", HTS_DEFAULT_USER_AGENT);

    const char *names[] = {"Firefox", "Chrome", "Opera", "MSIE", "Netscape", "Lynx", "Other"};

    for (const char *name : names) {
        roundTrip(app, name, "Custom/1.0 (%s)");
    }

    roundTrip(app, "Safari", "Custom/1.0 (%s)");

    app->initOptions();
    cOptions::prOptions["BrowserName"] = "Firefox";
    OptionsDialog dialog(app);
    QComboBox *browser = dialog.findChild<QComboBox *>("label1053_1");
    QComboBox *agents = dialog.findChild<QComboBox *>("label1053");
    expect(browser && browser->count() == 7, "browser names", browser ? QString::number(browser->count()) : "no combo");
    expect(agents->count() > 1, "Firefox presets", QString::number(agents->count()));

    for (const char *name : {"MSIE", "Netscape"}) {
        browser->setCurrentIndex(browser->findText(name));
        expect(agents->count() > 0 && agents->itemText(0).contains(name), QString("presets for ") + name, agents->itemText(0));
    }

    for (int b = 0; b < browser->count(); b++) {
        browser->setCurrentIndex(b);
        QStringList seen;

        for (int i = 0; i < agents->count(); i++) {
            expect(!seen.contains(agents->itemText(i)), "no duplicate preset", agents->itemText(i));
            seen << agents->itemText(i);
        }
    }

    app->initOptions();
    {
        OptionsDialog d(app);
        QComboBox *browsers = d.findChild<QComboBox *>("label1053_1");
        QComboBox *ids = d.findChild<QComboBox *>("label1053");
        browsers->setCurrentIndex(browsers->findText("Other"));
        expect(ids->itemText(ids->count() - 1) == HTS_NOPARAM, "(none) ends the agent list", ids->itemText(ids->count() - 1));
        ids->setCurrentIndex(ids->count() - 1);
        d.getFromGUI();
        cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
        const QStringList a = app->engineArguments(0);
        const int f = a.indexOf("-F");
        expect(f >= 0 && a.value(f + 1).isEmpty(), "(none) sends no User-Agent", a.join('|'));
    }

    app->initOptions();
    {
        OptionsDialog d(app);
        d.findChild<QComboBox *>("label1053")->setEditText("MyBot/1.0");
        d.findChild<QComboBox *>("label1054")->setEditText("<!-- x -->");
        d.getFromGUI();
        expect(cOptions::prOptions["BrowserID"].toString() == "MyBot/1.0", "typed User-Agent", cOptions::prOptions["BrowserID"].toString());
        expect(cOptions::prOptions["Footer"].toString() == "<!-- x -->", "typed footer", cOptions::prOptions["Footer"].toString());
        QLineEdit *footer = d.findChild<QComboBox *>("label1054")->lineEdit();
        footer->clear();

        for (int i = 0; i < 300; i++) {
            footer->insert(QString(QChar(0xe9)));
        }

        d.getFromGUI();
        cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
        const QStringList a = app->engineArguments(0);
        const int f = a.indexOf("-%F");
        expect(f >= 0 && a.value(f + 1) == QString(126, QChar(0xe9)), "typed footer fits the engine in UTF-8", a.join('|'));
    }

    // Only "Other" is translated, because the engine receives "(none)" as a value.
    QTemporaryDir langDir;
    QFile langFile(langDir.filePath("Test.txt"));
    expect(langFile.open(QIODevice::WriteOnly) && langFile.write("LANGUAGE_NAME\r\nTest\r\nOther\r\nAutre\r\n(none)\r\n(aucun)\r\n") > 0, "write a catalog");
    langFile.close();
    cTranslator langTr;
    langTr.loadTranslation(langFile.fileName());
    app->initOptions();
    {
        OptionsDialog d(app);
        QComboBox *browsers = d.findChild<QComboBox *>("label1053_1");
        QComboBox *ids = d.findChild<QComboBox *>("label1053");
        QComboBox *footers = d.findChild<QComboBox *>("label1054");
        expect(browsers->currentIndex() == 6 && browsers->currentText() == "Autre", "a saved Other shows translated", browsers->currentText());
        ids->setCurrentIndex(ids->count() - 1);
        footers->setCurrentIndex(footers->count() - 1);
        expect(ids->currentText() == HTS_NOPARAM && footers->currentText() == HTS_NOPARAM, "(none) stays English", ids->currentText() + "|" + footers->currentText());
        d.getFromGUI();
        expect(cOptions::prOptions["BrowserName"].toString() == "Other", "Other is saved in English", cOptions::prOptions["BrowserName"].toString());
        expect(cOptions::prOptions["BrowserID"].toString() == HTS_NOPARAM, "(none) agent is saved", cOptions::prOptions["BrowserID"].toString());
        expect(cOptions::prOptions["Footer"].toString() == HTS_NOPARAM, "(none) footer is saved", cOptions::prOptions["Footer"].toString());
        cOptions::prOptions["CurrentUrl"] = QString("http://example.com/");
        const QStringList a = app->engineArguments(0);
        const int ua = a.indexOf("-F"), foot = a.indexOf("-%F");
        expect(ua >= 0 && a.value(ua + 1).isEmpty() && foot >= 0 && a.value(foot + 1).isEmpty(), "no User-Agent and no footer", a.join('|'));
    }
    {
        OptionsDialog d(app);
        QComboBox *browsers = d.findChild<QComboBox *>("label1053_1");
        expect(browsers->count() == 7 && browsers->currentIndex() == 6, "a saved Other adds no eighth row", QString::number(browsers->count()));
    }
    langTr.loadTranslation(QString()); // back to English

    const QString saved = "-*<b>* +*.gif +*.jpg +*.png +*.jpeg +*.ico +*.tif +*.bmp";
    app->initOptions();
    {
        OptionsDialog d(app);
        d.findChild<QTextEdit *>("scanList")->setPlainText(saved);
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() == QDialog::Accepted, "OK accepts, so a running mirror gets the change");
    }
    {
        OptionsDialog d(app);
        expect(d.findChild<QTextEdit *>("scanList")->toPlainText() == saved, "saved rules come back as typed");
        expect(d.findChild<QCheckBox *>("label1021_3")->isChecked(), "Images stays ticked when the dialog opens again");
    }
    {
        OptionsDialog d(app);
        QTextEdit *box = d.findChild<QTextEdit *>("scanList");
        QCheckBox *imagesBox = d.findChild<QCheckBox *>("label1021_3");
        const QString typed = "-*<b>*\n+*a&lt;b*";

        box->setPlainText(typed);
        imagesBox->click();
        imagesBox->click();
        expect(box->toPlainText() == typed, "rules that look like HTML stay as typed");
    }

    QAction *open = app->findChild<QAction *>("openProjAct");
    expect(open && open->shortcut() == QKeySequence("Ctrl+O"), "Open shortcut", open ? open->shortcut().toString() : "no action");

    treeActivate(app);
    browseProject(app);
    projectCategory(app);
    projectNameInfo(app);
    projectNameCleaned(app);
    chosenCategory(app);
    winprofileFirst(app);
    dropOnProjectPage(app);
    dropOnUrlPage(app);
    openFillsName(app, lastBase.path());
    openFromPath(app);
    dropOnWindow(app);
    typedNameHeld(app);
    labelKeys(app);
    fieldLabelColons(app);
    unknownKeysNotAdded(app);
    dialogKeysKnown(app);

    {
        OptionsDialog d(app);
        expect(d.findChild<QLabel *>("labelExt")->text() != cTranslator::translate(_LIVE_RULES), "with no mirror, the rules tip is the usual one");
    }

    {
        OptionsDialog d(app);
        d.findChild<QTextEdit *>("scanList")->setPlainText("+*.png " + QString(32000, 'b'));
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() == QDialog::Accepted, "with no mirror, OK saves rules a mirror could not take");
    }

    {
        OptionsDialog d(app);
        d.findChild<QTextEdit *>("scanList")->setPlainText("+*.png \"+*.jpg\"");
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() == QDialog::Accepted, "with no mirror, OK saves a rule a mirror would refuse");
    }

    {
        app->engine.newOpt(); // as during a mirror
        OptionsDialog d(app);
        expect(d.findChild<QLabel *>("labelExt")->text() == cTranslator::translate(_LIVE_RULES), "the rules tip says they apply now");
    }
    {
        OptionsDialog d(app);
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() == QDialog::Accepted, "OK accepts saved rules left untouched, even ones the mirror cannot take");
    }
    {
        cOptions::prOptions["WildCardFilters"] = QString("+*.png\n" + QString(32000, 'b'));
        OptionsDialog d(app);
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() == QDialog::Accepted, "OK accepts untouched saved rules that hold a newline");
    }
    {
        // One rule per line is too long for the engine, but the saved text puts one space between rules.
        QStringList many;

        for (int i = 0; i < 2800; i++) {
            many << QString("+*.ext%1").arg(i, 4, 10, QChar('0'));
        }

        OptionsDialog d(app);
        d.findChild<QTextEdit *>("scanList")->setPlainText(many.join('\n'));
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() == QDialog::Accepted, "OK accepts a long rule list, one per line, that the engine takes once saved");
        expect(cOptions::prOptions["WildCardFilters"].toString() == many.join(' '), "the list is saved on one line");
    }
    {
        OptionsDialog d(app);
        d.findChild<QTextEdit *>("scanList")->setPlainText("+*.png  +*.gif\n\n-*.zip \n");
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(cOptions::prOptions["WildCardFilters"] == "+*.png +*.gif\r\n-*.zip", "the rules keep their lines, with CRLF", cOptions::prOptions["WildCardFilters"].toString());
        OptionsDialog again(app);
        expect(again.findChild<QTextEdit *>("scanList")->toPlainText() == "+*.png +*.gif\n-*.zip", "the rules come back on their lines", again.findChild<QTextEdit *>("scanList")->toPlainText());
    }
    {
        const QString before = cOptions::prOptions["WildCardFilters"].toString();
        const QString unreadable = "+*.gif " + QString(32000, 'a');
        OptionsDialog d(app);
        QTextEdit *box = d.findChild<QTextEdit *>("scanList");
        box->setPlainText(unreadable);
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() != QDialog::Accepted, "OK keeps the dialog open over rules the mirror cannot take");
        expect(box->toPlainText() == unreadable, "the refused edit stays in the box");
        expect(cOptions::prOptions["WildCardFilters"].toString() == before, "the refused edit is not saved");
        expect(d.findChild<QLabel *>("labelExt")->text() == cTranslator::translate(_LIVE_RULES_BAD), "the rules tip says why");
        expect(d.findChild<QListWidget *>("pageList")->currentRow() == 1, "the dialog shows the Scan Rules page");
        box->setPlainText("+*.png");
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() == QDialog::Accepted, "OK closes once the rules are fixed");
    }
    {
        const QString before = cOptions::prOptions["WildCardFilters"].toString();
        OptionsDialog d(app);
        QTextEdit *box = d.findChild<QTextEdit *>("scanList");
        box->setPlainText("+*.png\n\"+*.jpg\"\n-*.zip");
        d.findChild<QPushButton *>("buttonOk")->click();
        expect(d.result() != QDialog::Accepted, "OK keeps the dialog open over a rule the mirror refuses");
        expect(box->toPlainText() == "+*.png\n\"+*.jpg\"\n-*.zip", "the edit with the refused rule stays in the box");
        expect(cOptions::prOptions["WildCardFilters"].toString() == before, "the edit with the refused rule is not saved");
        expect(d.findChild<QLabel *>("labelExt")->text() == cTranslator::translate(_LIVE_RULES_BAD) + "\n\"+*.jpg\"",
               "the rules tip names the refused rule");
        expect(d.findChild<QListWidget *>("pageList")->currentRow() == 1, "the dialog shows the Scan Rules page for the refused rule");
    }
    {
        OptionsDialog d(app);
        QListWidget *list = d.findChild<QListWidget *>("pageList");
        d.show();
        list->setCurrentRow(1);
        QTextEdit *box = d.findChild<QTextEdit *>("scanList");
        box->setPlainText("+*.png\n\"+*.jpg\"");
        clickPage(list, 2); // Limits
        expect(list->currentRow() == 1 && list->selectedItems() == QList<QListWidgetItem *> {list->item(1)} && d.findChild<QWidget *>("rulezForm")->isVisible(),
               "the Scan Rules page cannot be left over a rule the mirror refuses, and stays the selected name", QString::number(list->currentRow()));
        expect(d.findChild<QLabel *>("labelExt")->text() == cTranslator::translate(_LIVE_RULES_BAD) + "\n\"+*.jpg\"", "leaving the page names the refused rule");
        box->setPlainText("+*.png");
        clickPage(list, 2);
        list->setCurrentRow(1);
        expect(d.findChild<QLabel *>("labelExt")->text() == cTranslator::translate(_LIVE_RULES), "fixed rules bring the usual live tip back");
        box->setPlainText("+*.png\n\"+*.jpg\"");
        box->setFocus();
        list->setCurrentRow(9); // a page chosen by code
        expect(list->currentRow() == 1 && d.focusWidget() == box, "a page chosen by code cannot take the page either, and the box keeps the focus",
               QString::number(list->currentRow()));
        QStringList boxes;
        QTimer closer;
        QObject::connect(&closer, &QTimer::timeout, &closer, [&boxes] {
            if (QMessageBox *b = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                boxes << b->text();
                b->buttons().first()->click();
            }
        });
        closer.start(20);
        d.findChild<QLineEdit *>("editPause")->setText("99999999999999999999"); // too large in any build
        d.findChild<QPushButton *>("pushDefault")->click();
        expect(boxes.isEmpty() && list->currentRow() == 1, "a bad number elsewhere does not pull the page off a refused rule", boxes.join(" | "));
        d.findChild<QLineEdit *>("editPause")->clear();
        box->setPlainText("+*.png");
        clickPage(list, 2);
        expect(list->currentRow() == 2, "the page can be left once the rules are fixed", QString::number(list->currentRow()));
    }
    {
        OptionsDialog d(app);
        QListWidget *list = d.findChild<QListWidget *>("pageList");
        list->setCurrentRow(1);
        d.findChild<QTextEdit *>("scanList")->setPlainText("+*.png\n\"+*.jpg\"");
        app->engine.freeOpt(); // the mirror ended
        list->setCurrentRow(2);
        app->engine.newOpt();
        expect(list->currentRow() == 2, "once the mirror ends, the page can be left", QString::number(list->currentRow()));
    }
    app->engine.freeOpt();
    mirrorEndsUnderWarning(app);

    proxyPasswordHidden(app);
    hostAliasCap(app);
    systemProxyOffer(app);
    limitAndPortFields(app);
    proxyHostPort(app);
    proxyPortHint(app);
    connPerSecondField(app);
    typedLimits(app);
    typedNumbers(app);
    sizeAndPauseFields(app);
    rangeRefused(app);
    connectionsField(app);
    unparsedNumber(app);
    mimePresets(app);
    ruleBuilder(app);
    rulePresets(app);
    userStructure(app);
    userStructureDroppedRows(app);
    livePages(app);
    helpTopicPerTab();
    tabOrder(app);
    buildPageRows(app);
    cookiesFilter(app);
    presetLists(app);
    pausePastInt(app);
    saveDefaultKeepsProject(app);
    optionGroups(app);
    optionPageLayout(app);
    pageList(app);
    optionsCentred(app);
    buttonBoxes(app);
    helpLast(app);
    lockedLine(app);
    listOutOfRange(app);
    acceptHelp(app);

    // Never delete app: its destructor asks "really quit?" in a modal box.
    std::printf("%s\n", failures == 0 ? "PASS" : "FAILED");
    std::fflush(stdout);
    _exit(failures == 0 ? 0 : 1);
}
