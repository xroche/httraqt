// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// This test checks the URL page's action combo: Update on a cached project, the Continue check, its description, and what keeps or restores it.
// It also checks that screen readers read the page titles as headings.

#include "testacl.h" // before httraqt.h, whose "using namespace std" makes the byte of windows.h ambiguous
#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "usersettings.h"
#include "testdir.h"

namespace
{
enum Page { Start, NewProject, Options, Confirm }; // order of HTTraQt::widgets
enum Action { Download, Questions, GetFiles, Sites, TestLinks, Continue, Update };

HTTraQt *app;
QString boxText; // the text of the last message box closed

[[noreturn]] void fail(const char *why)
{
    std::printf("FAIL: %s\n", why);
    std::fflush(nullptr);
    std::_Exit(1);
}

QComboBox *combo()
{
    return app->widgets[Options]->findChild<QComboBox *>("comboAction");
}

QLabel *modeTitle()
{
    return app->widgets[Options]->findChild<QLabel *>("modeTitle");
}

QString description()
{
    const QString body = app->widgets[Options]->findChild<QLabel *>("label03_2")->text();
    return modeTitle()->isHidden() ? body : modeTitle()->text() + "\n\n" + body;
}

QAccessible::Role role(QWidget *w)
{
    QAccessibleInterface *face = QAccessible::queryAccessibleInterface(w);
    return face == nullptr ? QAccessible::NoRole : face->role();
}

void makeProject(const QString &base, const QString &name, bool cache)
{
    if (!QDir().mkpath(base + "/" + name + "/hts-cache")) {
        fail("cannot create the project");
    }

    QFile f(base + "/" + name + "/hts-cache/new.zip");

    if (cache && !f.open(QIODevice::WriteOnly)) {
        fail("cannot create the cache");
    }
}

void addCacheFiles(const QString &base, const QString &name, const QStringList &files)
{
    makeProject(base, name, false);

    for (const QString &file : files) {
        QFile f(base + "/" + name + "/hts-cache/" + file);

        if (!f.open(QIODevice::WriteOnly)) {
            fail("cannot create a cache file");
        }
    }
}

void openPage(const QString &base, const QString &name)
{
    app->currentWorkDir = base;
    app->currentProject = name;
    app->activatePage(Options);
    app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText("http://example.com/");
}

/// Opens @p name from the project page, which loads its saved profile.
void openProject(const QString &base, const QString &name)
{
    app->widgets[NewProject]->findChild<QLineEdit *>("editBasePath")->setText(base);
    app->widgets[NewProject]->findChild<QComboBox *>("comboProjName")->setEditText(name);
    app->currentTab = NewProject;
    app->activatePage(Options);
}

void saveAction(const QString &base, const QString &name, int action)
{
    app->SetProfile("CurrentAction", action);

    if (!app->saveOptionsTo(base + "/" + name + "/hts-cache/winprofile.ini")) {
        fail("cannot save the project profile");
    }
}

void next()
{
    boxText.clear();
    app->activatePage(Confirm);
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)).removeRecursively(); // a clean run
    app = new HTTraQt(0, Qt::Window);

    QTimer clicker;
    QObject::connect(&clicker, &QTimer::timeout, &clicker, [] {
        if (QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxText = box->text();
            box->buttons().first()->click();
        }
    });
    clicker.start(50);

    QTimer::singleShot(0, app, [] {
        const QString base = testDir() + "/actionpage-base";
        QDir(base).removeRecursively();
        makeProject(base, "cached", true);
        makeProject(base, "empty", false);

        openPage(base, "empty");
        const int help[] = {_MOD00, _MOD01, _MOD02, _MOD03, _MOD04, _MOD06, _MOD05};

        for (int action = Update; action >= Download; action--) {
            combo()->setCurrentIndex(action);

            if (description() != app->translate(help[action])) {
                std::printf("action %d shows \"%s\"\n", action, qPrintable(description()));
                fail("an action shows the help text of another one");
            }

            const QString title = modeTitle()->text();

            if (modeTitle()->isHidden() || !title.startsWith("- ") || !title.endsWith(" -")) {
                std::printf("action %d has the title \"%s\"\n", action, qPrintable(title));
                fail("the action's title is missing or lost its dashes");
            }

            if (QAccessible::queryAccessibleInterface(modeTitle())->text(QAccessible::Name) != title.mid(2).chopped(2)) {
                fail("the heading's spoken name is not its title without the dashes");
            }
        }

        if (role(modeTitle()) != QAccessible::Heading) {
            fail("the action's title is not read as a heading");
        }

        if (role(app->widgets[Options]->findChild<QLabel *>("label03_2")) != QAccessible::StaticText) {
            fail("the action's description is read as a heading");
        }

        QLabel *welcome = app->widgets[Start]->findChild<QLabel *>("welcomeTitle");

        if (role(welcome) != QAccessible::Heading || welcome->text() != app->translate(_WELCOME).section("\n\n", 0, 0)) {
            fail("the welcome page's title is not read as a heading");
        }

        for (int action : {Questions, GetFiles, Sites, TestLinks}) {
            openPage(base, "cached");
            combo()->setCurrentIndex(action);
            next();

            if (combo()->currentIndex() != action || app->currentTab != Confirm) {
                fail("a cached project changed an action other than Download");
            }
        }

        combo()->setCurrentIndex(Download);
        openPage(base, "cached");

        if (combo()->currentIndex() != Update) {
            fail("Download on a cached project did not become Update");
        }

        if (description() != app->translate(_MOD05)) {
            fail("the description did not follow the action the program set");
        }

        app->setLangGUI(); // what the Preferences > Language menu runs

        if (combo()->currentIndex() != Update) {
            fail("a language switch changed the action");
        }

        for (int action : {Continue, Update}) {
            openPage(base, "empty");
            combo()->setCurrentIndex(action);
            next();

            if (app->currentTab != Options) {
                fail("Next continued a project with no cache");
            }

            if (boxText != app->translate(_NO_CACHE_CONTINUE)) {
                fail("no message said there is no cache");
            }
        }

        // Update wants a new.* cache, and Continue takes an old.* one too, as WinHTTrack does.
        const struct {
            const char *name;
            QStringList files;
            bool update, resume;
        } caches[] = {
            {"ndx-only", {"new.ndx"}, false, false},
            {"dat-ndx", {"new.dat", "new.ndx"}, true, true},
            {"old-zip", {"old.zip"}, false, true},
        };

        for (const auto &c : caches) {
            addCacheFiles(base, c.name, c.files);
            combo()->setCurrentIndex(Download);
            openPage(base, c.name);

            if ((combo()->currentIndex() == Update) != c.update) {
                fail("Download became Update on the wrong cache files");
            }

            combo()->setCurrentIndex(Continue);
            next();

            if ((app->currentTab == Confirm) != c.resume || (boxText == app->translate(_NO_CACHE_CONTINUE)) == c.resume) {
                fail("Continue took the wrong cache files");
            }
        }

        openPage(base, "empty");
        combo()->setCurrentIndex(GetFiles);
        next();
        openPage(base, "empty"); // Back from the confirm page

        if (combo()->currentIndex() != GetFiles) {
            fail("Back on a project with no cache changed the action");
        }

        makeProject(base, "saved-sites", false);
        saveAction(base, "saved-sites", Sites);
        makeProject(base, "saved-test", true);
        saveAction(base, "saved-test", TestLinks);
        makeProject(base, "saved-high", false);
        saveAction(base, "saved-high", 9);
        makeProject(base, "saved-low", false);
        saveAction(base, "saved-low", -1);
        makeProject(base, "saved-none", false);
        {
            QSettings defaults = userSettings();
            defaults.setValue("CurrentAction", TestLinks); // as older versions saved it
        }

        openProject(base, "saved-sites");

        if (combo()->currentIndex() != Sites) {
            fail("opening a project did not restore its saved action");
        }

        combo()->setCurrentIndex(GetFiles);
        app->activatePage(NewProject); // Back
        openProject(base, "saved-sites");

        if (combo()->currentIndex() != GetFiles) {
            fail("Back to the project page and Next again lost the chosen action");
        }

        openProject(base, "saved-test");

        if (combo()->currentIndex() != TestLinks) {
            fail("opening a cached project did not restore its saved action");
        }

        combo()->setCurrentIndex(Sites);
        app->widgets[Options]->findChild<QTextEdit *>("textEdit")->setText("http://example.com/");
        next();
        app->readSettings(true); // what "Load default options" runs
        app->activatePage(Options); // Back

        if (combo()->currentIndex() != Sites) {
            fail("loading the defaults on the confirm page lost the chosen action");
        }

        for (const char *name : {"saved-high", "saved-low"}) {
            openProject(base, name);

            if (combo()->currentIndex() != Download) {
                fail("a saved action out of range did not give Download");
            }
        }

        openProject(base, "saved-none");

        if (combo()->currentIndex() != Download) {
            fail("a new project took the action from the defaults");
        }

#ifdef Q_OS_WIN
        // A project under a base folder that everyone reads. Each check prints, so one failure does not hide the next.
        const QString shared = base + "/shared";
        QFile old(shared + "/old/hts-cache/winprofile.ini");

        if (!QDir().mkpath(shared) || !shareWithEveryone(shared) || !QDir().mkpath(shared + "/old/hts-cache")
                || !old.open(QIODevice::WriteOnly) || old.write("[Main]\n") < 0) {
            fail("cannot make the shared projects");
        }

        old.close();
        app->currentWorkDir = shared;
        bool aclOk = true;
        const auto check = [&aclOk](bool ok, const char *what) {
            if (!ok) {
                std::printf("FAIL: %s\n", what);
                aclOk = false;
            }
        };

        for (const char *name : {"new", "old"}) {
            app->currentProject = name;
            const QString cache = shared + "/" + name + "/hts-cache";
            check(app->writeSettings(false), "a project in a shared folder is saved");
            check(onlyOwnerReads(cache + "/winprofile.ini"), "its winprofile.ini is owner-only");
            check(onlyOwnerReads(cache), "its hts-cache is owner-only");
        }

        // Save options as writes outside hts-cache, where the folder keeps its rights.
        check(app->saveOptionsTo(shared + "/saved.ini") && onlyOwnerReads(shared + "/saved.ini"), "a profile saved as is owner-only");
        check(app->saveOptionsTo(shared + "/saved.ini") && onlyOwnerReads(shared + "/saved.ini"), "and stays so when saved again");

        if (!aclOk) {
            fail("a saved profile is readable by others");
        }

        app->currentWorkDir = base;
#endif

        app->writeSettings(true);

        if (userSettings().contains("CurrentAction")) {
            fail("saving the defaults kept an action");
        }

        std::printf("actionpage: all checks passed\n");
        std::fflush(stdout);
        std::_Exit(0); // the main window is not torn down
    });
    QTimer::singleShot(60000, &qapp, [] {
        fail("timed out");
    });

    return qapp.exec();
}
