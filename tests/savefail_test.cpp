// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A profile that is a link is never saved, and a launch then stops before it copies anything into the project.

#include <cstdio>
#include <cstdlib>
#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QTimer>
#include "httraqt.h"

static int failures = 0;
static int boxes = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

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

static bool isPrivate(const QString &path)
{
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                            | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    return QFileInfo::exists(path) && (QFileInfo(path).permissions() & others) == 0;
}

int main(int argc, char **argv)
{
    QApplication qapp(argc, argv);
    const QFileDevice::Permissions shared = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadOther;
    const QString base = QCoreApplication::applicationDirPath() + "/savefail-base";
    QDir(base).removeRecursively();
    const QString victim = base + "/victim.txt";
    const QString chosen = base + "/cookies-src.txt";
    expect(write(victim, "keep\n") && QFile::setPermissions(victim, shared), "victim file");
    expect(write(chosen, "cookie\n"), "chosen cookies");
    expect(QDir().mkpath(base + "/p/hts-cache") && QFile::link(victim, base + "/p/hts-cache/winprofile.ini"), "profile link");

    HTTraQt *app = new HTTraQt(0, Qt::Window);

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        if (QMessageBox *m = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            boxes++;
            m->button(QMessageBox::Yes)->click();
        }
    });
    answer.start(50);

    app->currentWorkDir = base;
    app->currentProject = "p";
    app->SetProfile("CookiesFile", chosen);
    expect(!app->writeSettings(false), "a profile link is not saved");
    expect(boxes == 1, "the user is told");
    app->launch();
    expect(boxes == 2, "the launch tells the user too");
    expect(!QFile::exists(base + "/p/hts-cache/cookies.txt"), "the launch stops before the cookies copy");
    expect(!QFile::exists(base + "/p/hts-log.txt"), "the launch stops before the engine");
    expect(!app->saveOptionsTo(base + "/p/hts-cache/winprofile.ini"), "Save options as refuses the link");
    expect(read(victim) == "keep\n" && !isPrivate(victim), "the link target is untouched");

    app->currentProject = "q";
    expect(app->writeSettings(false) && isPrivate(base + "/q/hts-cache/winprofile.ini"), "a new profile is private");

    expect(write(base + "/r/hts-cache/winprofile.ini", "[Main]\n")
           && QFile::setPermissions(base + "/r/hts-cache/winprofile.ini", shared), "an old profile");
    app->currentProject = "r";
    app->getOptions();
    expect(isPrivate(base + "/r/hts-cache/winprofile.ini"), "opening a project makes its profile private");

    if (failures == 0) {
        std::printf("savefail: all checks passed\n");
    }

    std::fflush(stdout);
    std::_Exit(failures != 0); // the main window is not torn down
}
