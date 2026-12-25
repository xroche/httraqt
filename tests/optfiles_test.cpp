// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// "Load options..." and "Save options as..." use WinHTTrack's .opt files,
// and loading a project's hts-cache/winprofile.ini selects that project.

#include <cstdio>
#include <cstdlib>
#include <functional>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QTimer>
#include "httraqt.h"
#include "NewProjTab.h"

static int failures = 0;
static std::function<void(QFileDialog *)> onDialog;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static int depth(HTTraQt *app)
{
    int d = 0;
    app->GetProfile("Depth", d);
    return d;
}

// Runs @p slot and answers its file dialog with @p answer.
static void runDialog(HTTraQt *app, const char *slot, std::function<void(QFileDialog *)> answer)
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
        const QString filter = d->nameFilters().value(0);
        expect(filter.contains("*.opt") && filter.contains("winprofile.ini"), "the load filter shows .opt files and profiles");
        typeName(d, path);
    });
}

int main(int argc, char **argv)
{
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs); // a portal dialog is not a widget to answer
    QApplication qapp(argc, argv);
    const QString base = QCoreApplication::applicationDirPath() + "/optfiles-base";
    const QString elsewhere = base + "/elsewhere";
    const QString profile = base + "/proj/hts-cache/winprofile.ini";
    QDir(base).removeRecursively();
    expect(QDir().mkpath(base + "/x") && QDir().mkpath(base + "/proj/hts-cache") && QDir().mkpath(elsewhere), "folders");

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, [] {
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
    runDialog(app, "saveOptionsAs", [base](QFileDialog *d) {
        expect(d->defaultSuffix() == "opt", "saving adds .opt");
        expect(d->nameFilters().value(0).contains("*.opt"), "the save filter shows .opt files");
        typeName(d, base + "/x/saved");
    });
    if (!QFile::exists(base + "/x/saved.opt")) {
        std::printf("FAIL: the options are saved as saved.opt\n");
        std::fflush(stdout);
        std::_Exit(1); // the loads below would wait on a "file not found" box
    }

    expect(QFile::copy(base + "/x/saved.opt", profile), "a project profile");

    app->SetProfile("Depth", 9);
    load(app, base + "/x/saved.opt");
    expect(depth(app) == 3, "a .opt file loads");
    expect(app->currentProject.isEmpty() && app->currentWorkDir == elsewhere, "a .opt file outside hts-cache selects no project");

    app->SetProfile("Depth", 9);
    load(app, profile);
    expect(depth(app) == 3, "a project profile loads");
    expect(app->currentProject == "proj" && app->currentWorkDir == base, "a project profile selects its project");

    app->currentWorkDir = elsewhere;
    app->currentProject.clear();
    app->activatePage(1);
    load(app, profile);
    NewProjTab *page = static_cast<NewProjTab *>(app->widgets[1]);
    expect(page->editBasePath->text() == base && page->comboProjName->currentText() == "proj", "the project page shows it");

    app->currentTab = 2;
    app->currentProject = "other";
    load(app, profile);
    expect(app->currentProject == "other" && app->currentWorkDir == base, "a chosen project stays");

    if (failures == 0) {
        std::printf("optfiles: all checks passed\n");
    }

    std::fflush(stdout);
    std::_Exit(failures != 0); // the main window is not torn down
}
