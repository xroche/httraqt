// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Load and save options as .opt files, and a project's own profile selects that project, as in WinHTTrack.

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QAbstractButton>
#include <QTimer>
#include <QStandardPaths>
#include "httraqt.h"
#include "NewProjTab.h"
#include "OptionsTab.h"
#include "usersettings.h"
#include "check.h"
#include "testdir.h"

static std::function<void(QFileDialog *)> onDialog;

static int depth(HTTraQt *app)
{
    int d = 0;
    app->GetProfile("Depth", d);
    return d;
}

// Runs @p slot and answers its file dialog with @p answer.
static void runDialog(QObject *app, const char *slot, std::function<void(QFileDialog *)> answer)
{
    bool seen = false;
    onDialog = [&seen, answer](QFileDialog *d) {
        seen = true;
        answer(d);
    };
    expect(QMetaObject::invokeMethod(app, slot), slot);
    expect(seen, "a file dialog was shown");
    onDialog = nullptr;
}

static bool sayYes = false;

// Runs @p slot and answers Yes to its question.
static void confirm(HTTraQt *app, const char *slot)
{
    sayYes = true;
    expect(QMetaObject::invokeMethod(app, slot) && !sayYes, slot);
}

// Types @p path in the file name box and presses Open or Save.
static void typeName(QFileDialog *d, const QString &path)
{
    QLineEdit *name = d->findChild<QLineEdit *>("fileNameEdit");
    expect(name, "the file name box");

    if (name) {
        name->setText(path);
        static_cast<QDialog *>(d)->accept();
    }
}

static void load(HTTraQt *app, const QString &path)
{
    runDialog(app, "loadOptionsFromFile", [path](QFileDialog *d) {
        typeName(d, path);
    });
}

static QString suggestedName(QFileDialog *d)
{
    QLineEdit *name = d->findChild<QLineEdit *>("fileNameEdit");
    return name ? name->text() : QString();
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0); // FAIL lines survive a timeout
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs); // a portal dialog is not a widget to answer
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    const QString base = testDir() + "/optfiles-base";
    const QString elsewhere = base + "/elsewhere";
    const QString notProject = base + "/not-a-project";
    const QString profile = base + "/proj/hts-cache/winprofile.ini";
    const QString freshOpt = base + "/fresh/hts-cache/settings.opt";
    QDir(base).removeRecursively();
    expect(QDir().mkpath(notProject) && QDir().mkpath(base + "/proj/hts-cache") && QDir().mkpath(base + "/fresh/hts-cache")
           && QDir().mkpath(elsewhere), "folders");

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &poll, [] {
        QMessageBox *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());

        if (box && sayYes) {
            sayYes = false;
            box->button(QMessageBox::Yes)->click();
            return;
        }

        QFileDialog *d = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());

        if (d && onDialog) {
            auto answer = onDialog;
            onDialog = nullptr;
            answer(d);
        }
    });
    poll.start(50);

    app->currentWorkDir = elsewhere;
    app->currentProject.clear();
    expect(app->currentTab == 0, "the first page");

    app->SetProfile("Depth", 3);
    runDialog(app, "saveOptionsAs", [](QFileDialog *d) {
        expect(d->nameFilters().value(0).contains("*.opt"), "the save filter shows .opt files");
        expect(suggestedName(d) == "settings.opt", "with no project, saving suggests settings.opt");
        d->reject();
    });
    app->currentProject = "site";
    runDialog(app, "saveOptionsAs", [notProject](QFileDialog *d) {
        expect(suggestedName(d) == "site.opt", "saving suggests the project name");
        typeName(d, notProject + "/saved.opt");
    });
    app->currentProject.clear();
    runDialog(app, "saveOptionsAs", [notProject](QFileDialog *d) {
        typeName(d, notProject + "/typed");
    });
    expect(QFile::exists(notProject + "/typed") && !QFile::exists(notProject + "/typed.opt"), "a typed name is saved as typed");

    if (!QFile::exists(notProject + "/saved.opt")) {
        std::printf("FAIL: the options are saved as saved.opt\n");
        std::_Exit(1); // the loads below would wait on a "file not found" box
    }

    expect(QFile::copy(notProject + "/saved.opt", profile) && QFile::copy(notProject + "/saved.opt", freshOpt), "project files");

    app->SetProfile("Depth", 9);
    runDialog(app, "loadOptionsFromFile", [notProject](QFileDialog *d) {
        const QString filter = d->nameFilters().value(0);
        expect(filter.contains("*.opt") && filter.contains("winprofile.ini"), "the load filter shows .opt files and profiles");
        typeName(d, notProject + "/saved.opt");
    });
    expect(depth(app) == 3, "a .opt file loads");
    expect(app->currentProject.isEmpty() && app->currentWorkDir == elsewhere, "a .opt file outside hts-cache selects no project");

    app->SetProfile("Depth", 9);
    load(app, profile);
    expect(depth(app) == 3, "a project profile loads on the first page");
    expect(app->currentProject == "proj" && app->currentWorkDir == base, "a project profile selects its project");

    // A project with no winprofile.ini is selected by an options file in its hts-cache.
    NewProjTab *page = static_cast<NewProjTab *>(app->widgets[1]);
    load(app, freshOpt);
    expect(app->currentProject == "fresh", "an options file in hts-cache selects its project");
    app->activatePage(1);
    expect(page->comboProjName->currentText() == "fresh", "Next shows that project");
    app->activatePage(2);
    expect(depth(app) == 3, "options loaded for a project with no profile survive Next");

    app->currentWorkDir = elsewhere;
    app->currentProject.clear();
    app->activatePage(1);
    app->SetProfile("Depth", 9);
    load(app, profile);
    expect(depth(app) == 3, "a project profile loads on the project page");
    expect(page->editBasePath->text() == base && page->comboProjName->currentText() == "proj", "the project page shows it");

    app->currentWorkDir = elsewhere;
    app->currentProject.clear();
    app->activatePage(1);
    page->comboProjName->setEditText("newsite");
    app->SetProfile("Depth", 9);
    load(app, notProject + "/saved.opt");
    app->activatePage(2);
    expect(depth(app) == 3, "options loaded on the project page survive Next");

    // Project "five" keeps Depth 5, and saved.opt holds Depth 3.
    expect(QDir().mkpath(base + "/five/hts-cache"), "five");
    app->SetProfile("Depth", 5);
    app->SetProfile("CurrentUrl", QString("http://five.example/"));
    app->SetProfile("Category", QString("Five"));
    app->SetProfile("CurrentURLList", QString(base + "/five-list.txt"));
    app->SetProfile("CurrentAction", 1);
    runDialog(app, "saveOptionsAs", [base](QFileDialog *d) {
        typeName(d, base + "/five/hts-cache/winprofile.ini");
    });
    app->SetProfile("Depth", 3);
    app->SetProfile("CurrentUrl", QString("http://proj.example/"));
    app->SetProfile("CurrentURLList", QString());
    app->SetProfile("CurrentAction", 0);
    QFile::remove(profile); // no overwrite question
    runDialog(app, "saveOptionsAs", [profile](QFileDialog *d) {
        typeName(d, profile);
    });
    app->readSettings(true);
    const int globalDepth = depth(app);
    expect(globalDepth != 3 && globalDepth != 4 && globalDepth != 5 && globalDepth != 7, "the global Depth differs from every file");

    app->activatePage(0);
    app->currentWorkDir = base;
    app->currentProject = "five"; // as a project opened earlier leaves it
    load(app, notProject + "/saved.opt");
    app->activatePage(1);
    expect(page->comboProjName->currentText() == "five" && page->label03->text() == "http://five.example/"
           && page->comboProjCat->currentText() == "Five", "the project page shows the last project's URL and category");
    expect(depth(app) == 3, "showing the last project keeps the loaded options");
    page->comboProjName->setEditText("newsite2");
    app->activatePage(2);
    expect(depth(app) == 3, "a new project keeps the options loaded on the first page");

    app->activatePage(0);
    app->currentProject.clear();
    load(app, notProject + "/saved.opt");
    app->activatePage(1);
    page->selectProj("five");
    app->activatePage(2);
    expect(depth(app) == 5, "an existing project picked after a load gets its own options");
    OptionsTab *urlPage = static_cast<OptionsTab *>(app->widgets[2]);
    expect(urlPage->textEdit->toPlainText() == "http://five.example/" && !urlPage->urlListFile().isEmpty()
           && urlPage->comboAction->currentIndex() == 1, "the URL page shows five's URLs and action");

    // As in WinHTTrack, a new name after a loaded project starts from the defaults and an empty URL page.
    app->activatePage(1); // Back
    page->comboProjName->setEditText("newsite3");
    app->activatePage(2);
    expect(depth(app) == globalDepth, "a new project after a loaded one gets the default options");
    expect(urlPage->textEdit->toPlainText().isEmpty() && urlPage->urlListFile().isEmpty(), "a new project after a loaded one has no URLs");
    expect(urlPage->comboAction->currentIndex() == 0, "a new project after a loaded one gets the first action");

    app->activatePage(1);
    page->selectProj("five");
    app->activatePage(2);
    app->activatePage(1);
    page->selectProj("proj");
    app->activatePage(2);
    expect(depth(app) == 3 && urlPage->textEdit->toPlainText() == "http://proj.example/" && urlPage->comboAction->currentIndex() == 0,
           "another existing project after a loaded one gets its own options and URLs");

    // Options loaded from a file stay, but the URL page still empties.
    app->SetProfile("Depth", 4);
    app->SetProfile("CurrentUrl", QString("http://opt.example/"));
    app->SetProfile("CurrentAction", 1);
    runDialog(app, "saveOptionsAs", [notProject](QFileDialog *d) {
        typeName(d, notProject + "/withurl.opt");
    });
    app->activatePage(1);
    page->selectProj("five");
    app->activatePage(2);
    load(app, notProject + "/withurl.opt");
    app->activatePage(1);
    page->comboProjName->setEditText("newsite4");
    app->activatePage(2);
    expect(depth(app) == 4, "a new project after a loaded one keeps options loaded from a file");
    expect(urlPage->textEdit->toPlainText().isEmpty() && urlPage->comboAction->currentIndex() == 0,
           "a new project after a loaded one has no URLs even with options loaded from a file");

    app->SetProfile("Depth", 9);
    app->activatePage(1);
    page->selectProj("five");
    app->activatePage(2);
    expect(depth(app) == 5, "Back then Next on a project applies its options again");

    // A profile that is a link is never read, and options loaded from a file stay.
    const QString linked = base + "/linked/hts-cache/winprofile.ini";

    expect(QDir().mkpath(base + "/linked/hts-cache") && QFile::link(base + "/five/hts-cache/winprofile.ini", linked), "linked");

    // On Windows QFile::link makes a shortcut, which is a link only under a .lnk name.
    if (QFileInfo(linked).isSymLink()) {
        load(app, notProject + "/withurl.opt");
        app->activatePage(1);
        page->selectProj("linked");
        app->activatePage(2);
        expect(app->currentProject == "linked" && depth(app) == 4, "a project whose profile is a link keeps the options loaded from a file");
        expect(urlPage->textEdit->toPlainText().isEmpty(), "a project whose profile is a link has no URLs");
    } else {
        std::printf("SKIP: this system made no link for the linked-profile case\n");
    }

    // An option edited after the defaults are loaded or reset stays when a new name follows.
    const char *defaultSlots[] = {"loadDefaultOptions", "resetToDefault"};

    for (const char *slot : defaultSlots) {
        app->activatePage(1);
        page->selectProj("five");
        app->activatePage(2);
        confirm(app, slot);
        app->SetProfile("Depth", 7);
        app->activatePage(1);
        page->comboProjName->setEditText(QString("after-") + slot);
        app->activatePage(2);
        expect(depth(app) == 7, slot);
    }

    app->currentTab = 2;
    app->currentWorkDir = elsewhere;
    app->currentProject = "other";
    load(app, profile);
    expect(app->currentProject == "other" && app->currentWorkDir == elsewhere, "a chosen project stays");

    // A command-line mirror has an hts-cache and no profile.
    const QString cliCache = base + "/cli/hts-cache";
    expect(QDir().mkpath(cliCache), "cli");
    QFile zip(cliCache + "/new.zip");
    expect(zip.open(QIODevice::WriteOnly) && zip.write("zip") == 3, "cli cache");
    zip.close();
    app->activatePage(0);
    app->currentWorkDir = elsewhere;
    app->currentProject.clear();
    app->activatePage(1);
    page->editBasePath->setText(base);
    expect(page->comboProjName->findText("cli") >= 0, "a command-line mirror is listed");
    expect(page->comboProjName->findText("not-a-project") < 0, "a folder with no hts-cache is not listed");
    page->selectProj("cli");
    app->activatePage(2);
    expect(app->currentProject == "cli", "a command-line mirror opens");
    expect(QDir(cliCache).entryList(QDir::Files, QDir::Name) == QStringList({"new.zip"}), "opening it writes nothing before Start");
    expect(zip.open(QIODevice::ReadOnly) && zip.readAll() == "zip", "opening it keeps its cache");

    // The New Project page reads the category this way.
    expect(QDir().mkpath(base + "/zeros/hts-cache"), "zeros");
    QFile zeros(base + "/zeros/hts-cache/winprofile.ini");
    expect(zeros.open(QIODevice::WriteOnly) && zeros.write("Category=0123\n") == 14, "zeros profile");
    zeros.close();
    expect(HTTraQt::profileValue(base + "/zeros", "Category") == "0123", "a category keeps its leading zeros");

    // Browsing for the base folder saves that folder, never the options on screen as the defaults.
    userSettings().remove("Depth");
    app->SetProfile("Depth", 9);
    runDialog(page, "onBrowseProject", [&](QFileDialog * d) {
        typeName(d, elsewhere);
    });
    expect(userSettings().value("WorkDir").toString() == elsewhere, "Browse saves the base folder");
    expect(!userSettings().contains("Depth"), "Browse does not save the options as the defaults");

    if (failures == 0) {
        std::printf("optfiles: all checks passed\n");
    }

    std::_Exit(exitCode()); // the main window is not torn down
}
