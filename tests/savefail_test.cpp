// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A project file that is a link, or that cannot be written, is never saved: the user is told,
// and Start stays on its page before it copies anything into the project.
// "Save settings only" builds the top index once the project is saved.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLineEdit>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include "httraqt.h"
#include "usersettings.h"
#include "buttonPanel.h"
#include "ConfirmTab.h"
#include "NewProjTab.h"
#include "testperms.h"
#include "check.h"
#include "testdir.h"

static QStringList boxes;

static bool write(const QString &path, const QByteArray &data)
{
    QFile f(path);
    return QDir().mkpath(QFileInfo(path).absolutePath()) && f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
}

static QByteArray read(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Did exactly one box name @p path as not saved? It clears the list.
static bool toldNotSaved(const QString &path)
{
    const bool ok = boxes == QStringList{cTranslator::translate(_FILE_NOT_SAVED).arg(QDir::toNativeSeparators(path))};
    boxes.clear();
    return ok;
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    const QString base = testDir() + "/savefail-base";
    QDir(base).removeRecursively();
    const QString victim = base + "/victim.txt";
    const QString chosen = base + "/cookies-src.txt";
    expect(write(victim, "keep\n") && QFile::setPermissions(victim, sharedMode), "victim file");
    expect(write(chosen, "cookie\n"), "chosen cookies");

#ifndef Q_OS_MACOS // cfprefsd owns the plist's mode there, inside an owner-only ~/Library
    const QString conf = userSettings().fileName();
    expect(write(conf, "[General]\n") && QFile::setPermissions(conf, sharedMode), "a shared global config");
#endif

    HTTraQt *app = new HTTraQt(0, Qt::Window);
#ifndef Q_OS_MACOS
    expect(isPrivate(conf), "the global config becomes private at startup");
#endif

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [] {
        if (QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes << (m->textFormat() == Qt::PlainText ? m->text() : "rich: " + m->text());
            m->button(QMessageBox::Yes)->click();
        }
    });
    answer.start(50);
    app->currentWorkDir = base;
    app->SetProfile("CurrentUrl", QString("http://127.0.0.1:9/"));
    app->SetProfile("CookiesFile", chosen);

    // Start with a profile that is a link.
    const QString linked = base + "/p/hts-cache/winprofile.ini";
    expect(QDir().mkpath(base + "/p/hts-cache") && QFile::link(victim, linked), "profile link");
    app->currentProject = "p";
    app->currentTab = 3;
    app->activatePage(4);
    expect(app->currentTab == 3 && toldNotSaved(linked), "Start stays on its page after a refused save");
    expect(!QFile::exists(base + "/p/hts-cache/cookies.txt"), "and copies no cookies");

    // Start with a doit.log that is a link.
    const QString log = base + "/d/hts-cache/doit.log";
    expect(write(base + "/d/hts-cache/new.zip", "") && QFile::link(victim, log), "doit.log link");
    app->currentProject = "d";
    app->activatePage(4);
    expect(app->currentTab == 3 && toldNotSaved(log), "Start stays on its page after a refused doit.log");
    expect(!QFile::exists(base + "/d/hts-cache/cookies.txt"), "and copies no cookies either");

    // "Save settings only" with a profile that is a link.
    app->currentProject = "p";
    static_cast<ConfirmTab *>(app->widgets[3])->radioSave->setChecked(true);
    app->buttonsWidget->onNext();
    expect(app->currentTab == 3 && toldNotSaved(linked), "Save settings only stays on its page after a refused save");
    expect(!QFile::exists(base + "/index.html"), "a refused save builds no top index");

    expect(!app->saveOptionsTo(linked) && toldNotSaved(linked), "Save options as refuses a link");
    expect(read(victim) == "keep\n" && !isPrivate(victim), "the link target keeps its content and mode");

    // A failed write is reported too.
    const QString ro = base + "/w/hts-cache";
    expect(write(ro + "/winprofile.ini", "") && QFile::setPermissions(ro, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "read-only cache");
    app->currentProject = "w";
    expect(!app->writeSettings(false) && toldNotSaved(ro + "/winprofile.ini"), "a profile that cannot be written is reported");
    expect(!app->saveOptionsTo(ro + "/winprofile.ini") && toldNotSaved(ro + "/winprofile.ini"), "and so is Save options as");
    QFile::setPermissions(ro, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);

    // Only Start or Finish saves, so opening a project whose profile is refused goes on.
    NewProjTab *page = static_cast<NewProjTab *>(app->widgets[1]);
    page->editBasePath->setText(base);
    page->comboProjName->setEditText("p");
    expect(page->testIt() && boxes.isEmpty(), "opening a project that cannot be saved goes on");

    page->editBasePath->setText(base + "/missing/parent");
    page->comboProjName->setEditText("s");
    expect(page->testIt() && boxes.isEmpty() && QFileInfo(base + "/missing/parent/s/hts-cache").isDir(),
           "a base path with missing parents is created");
    boxes.clear();
    app->currentWorkDir = base;

    app->currentProject = "q";
    expect(app->writeSettings(false) && isPrivate(base + "/q/hts-cache/winprofile.ini"), "a new profile is private");

    expect(write(base + "/r/hts-cache/winprofile.ini", "[Main]\n")
           && QFile::setPermissions(base + "/r/hts-cache/winprofile.ini", sharedMode), "an old profile");
    app->currentProject = "r";
    app->getOptions();
    expect(isPrivate(base + "/r/hts-cache/winprofile.ini"), "opening a project makes its profile private");

    // "Save settings only" and Start with a project that can be saved.
    app->currentProject = "q";
    app->currentTab = 3;
    expect(write(base + "/q/index.html", "<html></html>"), "the engine lists only a project with its own index");
    app->buttonsWidget->onNext();
    expect(app->currentTab == 0 && boxes.isEmpty(), "Save settings only goes back to the first page");
    expect(read(base + "/index.html").contains("q/index.html"), "and lists the project in the top index");

    static_cast<ConfirmTab *>(app->widgets[3])->radioStart->setChecked(true);
    app->SetProfile("CurrentUrl", QString("http://127.0.0.1:9/")); // the pages above read the empty form
    app->SetProfile("CookiesFile", chosen);
    // A login bundle WinHTTrack left in the project folder turns re-login on.
    expect(write(base + "/q/site.hts", "# HTTrack bundle 1\ncookies\n"), "a login bundle in the project folder");
    app->currentTab = 3;
    app->activatePage(4);
    expect(app->currentTab == 4 && boxes.isEmpty(), "Start launches a project that can be saved");
    expect(read(base + "/q/hts-cache/cookies.txt") == "cookie\n", "and copies its cookies");
    expect(app->bundleDir == base + "/q", "and finds the login bundle in the project folder");

    if (failures == 0) {
        std::printf("savefail: all checks passed\n");
    } else {
        std::printf("boxes left: %s\n", qPrintable(boxes.join(" | ")));
    }

    std::fflush(stdout);
    std::_Exit(exitCode()); // the main window is not torn down
}
