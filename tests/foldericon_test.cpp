// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A base folder that HTTraQt creates gets its icon, and a folder that already existed is left alone.

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QComboBox>
#include <QStandardPaths>
#include "httraqt.h"
#include "NewProjTab.h"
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
    const QString text = QString::fromUtf16(reinterpret_cast<const char16_t *>(data.constData() + 2), (data.size() - 2) / 2);
    return data.startsWith("\xff\xfe") && text.contains("IconResource=") && text.contains(",0");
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

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    NewProjTab *page = static_cast<NewProjTab *>(app->widgets[1]);
#ifdef Q_OS_MACOS
    // The icon comes from the app bundle, which a test does not have.
    const bool icons = false;
#else
    const bool icons = true;
#endif

    page->editBasePath->setText(base + "/new/sites");
    page->comboProjName->setEditText("p");
    expect(page->testIt(), "a new base folder is accepted");
    expect(hasIcon(base + "/new/sites") == icons, "a base folder the project page creates gets the icon");
    expect(!QFile::exists(base + "/new" + iconFile), "but not its new parent");
    expect(!QFile::exists(base + "/new/sites/p" + iconFile), "nor the project folder");

    page->editBasePath->setText(base + "/old");
    expect(page->testIt(), "an existing base folder is accepted");
    expect(!QFile::exists(base + "/old" + iconFile), "an existing base folder is left alone");

    app->currentWorkDir = base + "/work";
    app->rebuildWorkDirView();
    expect(hasIcon(base + "/work") == icons, "a work folder the main window creates gets the icon");

    QFile::remove(base + "/work" + iconFile);
    app->rebuildWorkDirView();
    expect(!QFile::exists(base + "/work" + iconFile), "and only once");

    delete app;
    return exitCode();
}
