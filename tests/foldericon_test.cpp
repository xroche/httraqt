// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A base folder that HTTraQt creates gets its icon, and a folder that already existed is left alone.

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLineEdit>
#include <QComboBox>
#include <QStandardPaths>
#include "httraqt.h"
#include "NewProjTab.h"
#include "foldericon.h"
#include "check.h"
#include "testdir.h"

#if defined(Q_OS_WIN)
static const char iconFile[] = "/desktop.ini";
#else
static const char iconFile[] = "/.directory";
#endif

// Does @p dir hold the icon file this platform writes?
static bool hasIcon(const QString &dir)
{
    QFile f(dir + iconFile);
    if (!f.open(QIODevice::ReadOnly)) {
        return false;
    }
#if defined(Q_OS_WIN)
    const QByteArray data = f.readAll();
    if (!data.startsWith("\xff\xfe")) {
        return false;
    }
    const QString text = QString::fromUtf16(reinterpret_cast<const char16_t *>(data.constData() + 2), (data.size() - 2) / 2);
    return text.contains("IconResource=") && text.contains(",0");
#else
    return f.readAll() == "[Desktop Entry]\nIcon=httraqt\n";
#endif
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    const QString base = testDir() + "/foldericon";
    QDir(base).removeRecursively();
    expect(QDir().mkpath(base + "/old"), "an existing folder");
    expect(QDir().mkpath(base + "/up"), "another existing folder");

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    NewProjTab *page = app->newProjTab();
#ifdef Q_OS_MACOS
    // The icon comes from the app bundle, which a test does not have.
    const bool writesIconFile = false;
#else
    const bool writesIconFile = true;
#endif

    page->editBasePath->setText(base + "/new/sites");
    page->comboProjName->setEditText("p");
    expect(page->testIt(), "a new base folder is accepted");
    expect(hasIcon(base + "/new/sites") == writesIconFile, "a base folder the project page creates gets the icon");
    expect(!QFile::exists(base + "/new" + iconFile), "but not its new parent");
    expect(!QFile::exists(base + "/new/sites/p" + iconFile), "nor the project folder");
    expect(!QFile::exists(base + "/new/sites/p/hts-cache" + iconFile), "nor its cache folder");

    page->editBasePath->setText(base + "/old");
    expect(page->testIt(), "an existing base folder is accepted");
    expect(!QFile::exists(base + "/old" + iconFile), "an existing base folder is left alone");

    app->currentWorkDir = base + "/work";
    app->rebuildWorkDirView();
    expect(hasIcon(base + "/work") == writesIconFile, "a work folder the main window creates gets the icon");

    expect(makeBaseFolder(base + "/up/made/.."), "a path through .. is accepted");
    expect(!QFile::exists(base + "/up" + iconFile), "but the existing folder it names is left alone");
    expect(makeBaseFolder(base + "/slash/"), "a new folder with a trailing slash is accepted");
    expect(hasIcon(base + "/slash") == writesIconFile, "and gets the icon");

#ifndef Q_OS_WIN
    expect(QDir().mkpath(base + "/elsewhere/real") && QFile::link(base + "/elsewhere/real", base + "/link"), "a link to a folder");
    expect(makeBaseFolder(base + "/link/../linked"), "a path with .. after a link is accepted");
    expect(QFileInfo(base + "/elsewhere/linked").isDir() && !QFile::exists(base + "/linked"), "and created where the link leads");
#endif

    QFile file(base + "/file");
    expect(file.open(QIODevice::WriteOnly), "a regular file");
    file.close();
    expect(!makeBaseFolder(base + "/file/x"), "a folder under a regular file is refused");

#ifdef Q_OS_MACOS
    expect(QDir().mkpath(base + "/mac"), "a folder for the macOS icon");
    setMacFolderIcon(base + "/mac", HTTRAQT_TEST_ICNS);
    expect(QFile::exists(base + "/mac/Icon\r"), "macOS writes the custom icon file");
#endif

    delete app;
    return exitCode();
}
