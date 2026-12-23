// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/qtcatalog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QTranslator>

QString qtLocaleName(const QString &iso)
{
    // The engine names these by the bare language, Qt by a regional or written variant.
    if (iso == "zh") {
        return "zh_CN";
    }

    if (iso == "pt") {
        return "pt_PT";
    }

    if (iso == "no") {
        return "nb";
    }

    return QString(iso).replace('-', '_');
}

QString qtCatalogFile(const QString &iso, const QString &dir)
{
    const QString locale = qtLocaleName(iso);

    if (locale.isEmpty()) {
        return QString();
    }

    for (const char *prefix : {"qtbase_", "qt_"}) {
        const QString path = QDir(dir).filePath(prefix + locale + ".qm");

        if (QFileInfo(path).isFile()) {
            return path;
        }
    }

    return QString();
}

bool setQtTranslation(const QString &iso, const QString &dir)
{
    static QPointer<QTranslator> current;

    if (current) {
        QCoreApplication::removeTranslator(current);
        delete current;
    }

    const QString file = qtCatalogFile(iso, dir);

    if (file.isEmpty()) {
        return false;
    }

    QTranslator *t = new QTranslator(QCoreApplication::instance());

    if (!t->load(file)) {
        delete t;
        return false;
    }

    QCoreApplication::installTranslator(t);
    current = t;
    return true;
}
