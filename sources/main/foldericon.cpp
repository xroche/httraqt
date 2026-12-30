// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include "foldericon.h"

#if defined(Q_OS_WIN)
#include <windows.h>
#include <shlobj.h>
#elif !defined(Q_OS_MACOS)
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>
#endif

#ifndef Q_OS_MACOS
// Never overwrites a file, and never writes through a link.
static bool writeNew(const QString &path, const QByteArray &data)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::NewOnly) && f.write(data) == data.size();
}
#endif

static void setFolderIcon(const QString &dir)
{
#if defined(Q_OS_WIN)
    const QString ini = QDir::toNativeSeparators(dir + "/desktop.ini");
    const QString folder = QDir::toNativeSeparators(dir);
    const QString text = "[.ShellClassInfo]\r\nIconResource=" + QDir::toNativeSeparators(QCoreApplication::applicationFilePath())
                         + ",0\r\n";
    // UTF-16 with a BOM, because Explorer reads any other desktop.ini in the ANSI code page.
    QByteArray data("\xff\xfe");
    data.append(reinterpret_cast<const char *>(text.utf16()), text.size() * 2);

    if (!writeNew(ini, data)) {
        return;
    }

    SetFileAttributesW(reinterpret_cast<LPCWSTR>(ini.utf16()), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
    // Explorer reads desktop.ini only in a read-only or system folder, and a read-only one cannot be deleted.
    const DWORD attrs = GetFileAttributesW(reinterpret_cast<LPCWSTR>(folder.utf16()));

    if (attrs != INVALID_FILE_ATTRIBUTES) {
        SetFileAttributesW(reinterpret_cast<LPCWSTR>(folder.utf16()), attrs | FILE_ATTRIBUTE_SYSTEM);
    }

    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW, folder.utf16(), nullptr);
#elif defined(Q_OS_MACOS)
    setMacFolderIcon(dir, QCoreApplication::applicationDirPath() + "/../Resources/HTTraQt.icns");
#else
    // KDE reads .directory, and GNOME reads the gio metadata.
    writeNew(dir + "/.directory", "[Desktop Entry]\nIcon=httraqt\n");
    const QString gio = QStandardPaths::findExecutable("gio");
    const QString icon = QStandardPaths::locate(QStandardPaths::GenericDataLocation, "icons/hicolor/256x256/apps/httraqt.png");

    if (!gio.isEmpty() && !icon.isEmpty()) {
        QProcess::startDetached(gio, {"set", dir, "metadata::custom-icon", QUrl::fromLocalFile(icon).toString()});
    }

#endif
}

bool makeBaseFolder(const QString &dir)
{
    if (QFileInfo(dir).isDir()) {
        return true;
    }

    // cleanPath would resolve ".." without following links, so such a path is created as given and gets no icon.
    if (QDir::fromNativeSeparators(dir).split('/').contains("..")) {
        return QDir().mkpath(dir);
    }

    const QString path = QDir::cleanPath(dir);

    if (!QDir().mkpath(QFileInfo(path).path())) {
        return false;
    }

    // mkdir fails on a folder that exists, so one made by someone else meanwhile gets no icon.
    if (QDir().mkdir(path)) {
        setFolderIcon(QFileInfo(path).absoluteFilePath());
    }

    return QFileInfo(path).isDir();
}
