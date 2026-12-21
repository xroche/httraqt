// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QDir>
#include <QFileInfo>
#include "resourcedirs.h"

QStringList resourceRoots(const QString &appDir)
{
    // The bundle comes first, so an older install under /usr/local cannot shadow it.
    return QStringList() << appDir + "/../Resources" << "/usr/share/httraqt" << "/usr/local/share/httraqt" << appDir;
}

QString findResourceDir(const QStringList &roots, const QString &sub)
{
    for (const QString &root : roots) {
        const QString dir = root + "/" + sub + "/";

        if (QDir(dir).exists()) {
            return dir;
        }
    }

    return QString();
}

QStringList helpRoots(const QString &appDir)
{
    QStringList roots = QStringList() << appDir + "/../Resources/help";
#ifdef HTTRAQT_ENGINE_HTMLDIR
    roots << HTTRAQT_ENGINE_HTMLDIR;
#endif
    return roots;
}

QStringList langRoots(const QString &appDir)
{
    QStringList roots = QStringList() << appDir + "/../Resources/engine-lang";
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
