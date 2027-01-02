// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The settings saved under the old "KarboSoft" name are imported once, and the old store is left as is.
// A first start on macOS uses WebHTTrack's base folder when it holds a mirror.

#include <cstdio>
#include <cstdlib>
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPoint>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif
#include "httraqt.h"
#include "usersettings.h"

namespace
{
int failures = 0;

void check(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

bool write(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    return QDir().mkpath(QFileInfo(path).path()) && f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
}

// Makes @p base hold one mirror, as WebHTTrack leaves it.
bool addProject(const QString &base)
{
    return QDir().mkpath(base + "/site/hts-cache");
}

#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QStringList listing(const QString &path)
{
    return QDir(QFileInfo(path).path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
}
#endif
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir tmp;
    check(tmp.isValid(), "temporary folder");
    const QStringList recent{"/a/one.whtt", "/b/two.whtt"};
#if defined(Q_OS_MACOS)
    check(defaultWorkDir() == QDir::homePath() + "/Documents/My Web Sites", "a new install does not use Documents/My Web Sites");
#elif defined(Q_OS_WIN)
    check(defaultWorkDir() == QDir::homePath() + "/My Web Sites", "a new install does not use My Web Sites");
#else
    check(defaultWorkDir() == QDir::homePath() + "/websites", "a new install does not use ~/websites, as WebHTTrack does");
#endif

    {
        const QString home = tmp.filePath("wh");
        const QString sites = home + "/websites";
        const QString other = tmp.filePath("wh-other");
        const QString ini = home + "/.httrack.ini";
        check(QDir().mkpath(home) && webHttrackWorkDir(home).isEmpty(), "a home with no ~/websites gives a folder");
        check(QDir().mkpath(sites + "/empty") && webHttrackWorkDir(home).isEmpty(), "a ~/websites with no mirror gives a folder");
        check(write(ini, "path=" + other.toUtf8() + "\r\nlang=2\r\n") && addProject(other)
              && webHttrackWorkDir(home) == other, "the path= of ~/.httrack.ini is not used");
        check(addProject(sites) && webHttrackWorkDir(home) == other, "~/websites wins over the path= of ~/.httrack.ini");
        check(QDir(other).removeRecursively() && webHttrackWorkDir(home) == sites, "a path= with no mirror hides ~/websites");
        // A relative path= must not name a folder next to the current one.
        check(addProject(home + "/relative") && QDir::setCurrent(home), "cannot enter the home");
        const QByteArray bad[] = {"lang=2\r\n", "path=relative\r\n", QByteArray("\xff\0path\x01=\n", 9), "path=/" + QByteArray(70000, 'a')};
        for (const QByteArray &bytes : bad) {
            check(write(ini, bytes) && webHttrackWorkDir(home) == sites, "a bad ~/.httrack.ini hides ~/websites");
        }
#ifndef Q_OS_WIN
        check(QFile::remove(ini) && mkfifo(QFile::encodeName(ini).constData(), 0600) == 0 && webHttrackWorkDir(home) == sites,
              "a FIFO named .httrack.ini hides ~/websites");
#endif
        check(QFile::remove(ini) && QDir().mkpath(ini) && webHttrackWorkDir(home) == sites, "a folder named .httrack.ini hides ~/websites");
        QDir::setCurrent(tmp.path());
#ifndef Q_OS_WIN
        // The project list skips links, so a linked mirror alone would show an empty list.
        check(QDir(sites).removeRecursively() && QDir().mkpath(sites) && QFile::link(other + "/site", sites + "/site")
              && addProject(other) && webHttrackWorkDir(home).isEmpty(), "a linked mirror counts as a mirror");
#endif
    }

    // This part uses plain files, so it never touches the registry.
    {
        QSettings from(tmp.filePath("from.ini"), QSettings::IniFormat);
        QSettings to(tmp.filePath("empty.ini"), QSettings::IniFormat);
        QSettings none(tmp.filePath("none.ini"), QSettings::IniFormat);
        check(!copySettings(&from, to), "an empty old store is imported");
        check(!copySettings(nullptr, none), "a missing old store is imported");
        from.setValue("WorkDir", "/old");
        from.sync();
        check(!copySettings(&from, to), "an old version's settings are imported after the first run");
        check(!copySettings(&from, none), "an old version's settings are imported after a run with no old store");
        check(!to.contains("WorkDir") && !none.contains("WorkDir"), "a key is imported after the first run");
    }
    {
        QSettings from(tmp.filePath("from.ini"), QSettings::IniFormat);
        QSettings to(tmp.filePath("to.ini"), QSettings::IniFormat);
        to.setValue("NSWindow Frame main", "0 0 640 480"); // macOS writes its own keys here
        from.setValue("RecentProjects", recent);
        from.setValue("Group/Size", 42);
        from.sync();
        check(copySettings(&from, to), "the old store is not imported");
        check(to.value("WorkDir").toString() == "/old", "a plain key is not imported");
        check(to.value("RecentProjects").toStringList() == recent, "a list is not imported");
        check(to.value("Group/Size").toInt() == 42, "a group is not imported");

        to.setValue("WorkDir", "/new");
        check(!copySettings(&from, to), "a second import runs");
        check(to.value("WorkDir").toString() == "/new", "a second import overwrites a newer setting");
    }

#if defined(Q_OS_WIN)
    std::printf("settingsimport: the main window part needs the registry, skipped\n");
#else
    // The main window part below writes ~/.httrack.ini, so it needs the private home that ctest gives.
    if (qEnvironmentVariable("HTTRAQT_TEST_DIR").isEmpty() || QDir(qEnvironmentVariable("HTTRAQT_TEST_DIR")) != QDir::home()) {
        std::printf("FAIL: run it from ctest, which gives it a private home\n");
        return 1;
    }
#ifdef Q_OS_MACOS
    if (qEnvironmentVariableIsEmpty("CFFIXED_USER_HOME")) { // test mode does not move the preferences
        std::printf("FAIL: run it from ctest, which sets CFFIXED_USER_HOME\n");
        return 1;
    }
#endif
    const QString work = tmp.filePath("sites");
    QSettings old(QSettings::UserScope, "KarboSoft", "HTTraQt");
    old.clear();
    old.setValue("WorkDir", work);
    old.setValue("posSettings", QPoint(12, 34));
    old.setValue("Unknown/Number", 7);
    old.sync();
    {
        QSettings s = userSettings();
        s.clear();
        s.sync();
    }
    // Organization-wide keys belong to neither store.
    QSettings(QSettings::UserScope, "HTTrack").setValue("NewOrgKey", 1);
    QSettings(QSettings::UserScope, "KarboSoft").setValue("OldOrgKey", 1);
#ifndef Q_OS_MACOS // the preferences daemon owns the plist
    const QDateTime oldTime = QDateTime::currentDateTime().addDays(-10);
    {
        QFile f(old.fileName());
        check(f.open(QIODevice::ReadWrite) && f.setFileTime(oldTime, QFileDevice::FileModificationTime),
              "the old store's time cannot be set");
    }
    const QByteArray oldBytes = contents(old.fileName());
    const QStringList oldFiles = listing(old.fileName());
#endif

    HTTraQt *w = new HTTraQt(0, Qt::Window);
    QApplication::processEvents();
    check(w->currentWorkDir == work, "the main window does not start with the imported base folder");

    QSettings s = userSettings();
    check(s.fileName() != old.fileName(), "the new store is the old one");
    check(s.value("posSettings").toPoint() == QPoint(12, 34), "the main window does not import a point");
    check(s.value("Unknown/Number").toInt() == 7, "the main window does not import a group");
    s.setFallbacksEnabled(false);
    check(!s.contains("OldOrgKey"), "an organization-wide key is imported");

    QSettings reread(QSettings::UserScope, "KarboSoft", "HTTraQt");
    check(reread.value("WorkDir").toString() == work, "the old store lost a setting");
    reread.setFallbacksEnabled(false);
    check(reread.allKeys().size() == 3, "a key was added to or removed from the old store");
#ifndef Q_OS_MACOS
    check(contents(old.fileName()) == oldBytes, "the old store was written");
    check(listing(old.fileName()) == oldFiles, "a file was created next to the old store");
    check(QFileInfo(old.fileName()).lastModified() == oldTime, "the old store was rewritten");
#endif

    s.remove("WorkDir");
    s.sync();
    HTTraQt *fresh = new HTTraQt(0, Qt::Window);
    QApplication::processEvents();
    check(fresh->currentWorkDir == defaultWorkDir(), "a start with no saved base folder does not use the default one");

    s.setValue("WorkDir", QString());
    s.sync();
    HTTraQt *emptied = new HTTraQt(0, Qt::Window);
    QApplication::processEvents();
    check(emptied->currentWorkDir == defaultWorkDir(), "a saved empty base folder does not fall back to the default one");

    const QString oldSites = tmp.filePath("oldsites");
    check(addProject(oldSites) && write(QDir::homePath() + "/.httrack.ini", "path=" + oldSites.toUtf8() + "\r\n"), "cannot set up WebHTTrack's folder");
    s.remove("WorkDir");
    s.sync();
    HTTraQt *switched = new HTTraQt(0, Qt::Window);
    QApplication::processEvents();
#ifdef Q_OS_MACOS
    check(switched->currentWorkDir == oldSites, "a first start on macOS does not use WebHTTrack's folder");
#else
    check(switched->currentWorkDir == defaultWorkDir(), "a first start outside macOS uses WebHTTrack's folder");
#endif
    QFile::remove(QDir::homePath() + "/.httrack.ini");

    const QString older = QDir::homePath() + "/My Web Sites";
    s.setValue("WorkDir", older);
    s.sync();
    HTTraQt *kept = new HTTraQt(0, Qt::Window);
    QApplication::processEvents();
    check(kept->currentWorkDir == older, "a saved base folder was moved to the new default");
    s.sync();
    check(s.value("WorkDir").toString() == older, "a saved base folder was rewritten");
#endif

    if (failures == 0) {
        std::printf("settingsimport: all checks passed\n");
    }

    std::fflush(stdout);
    std::_Exit(failures == 0 ? 0 : 1); // the main window is not torn down
}
