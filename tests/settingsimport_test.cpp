// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The settings saved under the old "KarboSoft" name are imported once, and the old store is left as is.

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
    // macOS finds Documents from the account, not from the HOME that run_home sets.
    check(defaultWorkDir() == QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/My Web Sites"
          && defaultWorkDir().endsWith("/Documents/My Web Sites"), "a new install does not use Documents/My Web Sites");
#elif defined(Q_OS_WIN)
    check(defaultWorkDir() == QDir::homePath() + "/My Web Sites", "a new install does not use My Web Sites");
#else
    check(defaultWorkDir() == QDir::homePath() + "/websites", "a new install does not use ~/websites, as WebHTTrack does");
#endif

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
