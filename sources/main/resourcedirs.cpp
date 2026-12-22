// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDir>
#include <QFileInfo>
#include "resourcedirs.h"

// The copy the package carries: WinHTTrack's layout next to the .exe, or the macOS bundle's Resources.
static QString packaged(const QString &appDir, const char *windows, const char *macos)
{
#ifdef _WIN32
    Q_UNUSED(macos);
    return appDir + "/" + windows;
#else
    Q_UNUSED(windows);
    return appDir + "/../Resources/" + macos;
#endif
}

QStringList helpRoots(const QString &appDir)
{
    QStringList roots = QStringList() << packaged(appDir, "html", "help");
#ifdef HTTRAQT_ENGINE_HTMLDIR
    roots << HTTRAQT_ENGINE_HTMLDIR;
#endif
    return roots;
}

QStringList langRoots(const QString &appDir)
{
    QStringList roots = QStringList() << packaged(appDir, "lang", "engine-lang");
#ifdef HTTRAQT_ENGINE_LANGDIR
    roots << HTTRAQT_ENGINE_LANGDIR;
#endif
    return roots;
}

QUrl helpUrl(const QStringList &roots, const QString &page)
{
    const int hash = page.indexOf('#');
    const QString file = page.left(hash);
    QUrl url;

    for (const QString &root : roots) {
        if (QFileInfo(root + "/" + file).isFile()) {
            url = QUrl::fromLocalFile(root + "/" + file);
            break;
        }
    }

    if (url.isEmpty()) {
        url = QUrl("https://www.httrack.com/html/" + file);
    }

    if (hash >= 0) {
        url.setFragment(page.mid(hash + 1));
    }

    return url;
}

QString browseIndex(const QString &workDir, const QString &project)
{
    const QString projectIndex = QDir::cleanPath(workDir + "/" + project + "/index.html");
    const QString topIndex = QDir::cleanPath(workDir + "/index.html");

    if (QFileInfo(projectIndex).isFile()) {
        return projectIndex;
    }

    return QFileInfo(topIndex).isFile() ? topIndex : QString();
}
