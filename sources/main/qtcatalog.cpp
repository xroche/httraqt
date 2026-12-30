// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/qtcatalog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QPointer>
#include <QTranslator>

static QString translationsDir;

QString qtLocaleName(const QString &iso)
{
    // Qt names the Chinese and Portuguese files by country, the engine by language.
    if (iso == "zh") {
        return "zh_CN";
    }

    if (iso == "pt") {
        return "pt_PT";
    }

    return iso;
}

QLocale uiLocale(const QString &iso, const QLocale &system)
{
    const QLocale chosen(qtLocaleName(iso));
    return chosen.language() == system.language() && chosen.script() == system.script() ? system : chosen;
}

void setQtTranslationsDir(const QString &dir)
{
    translationsDir = dir;
}

static QString qtCatalogFile(const QString &iso)
{
    const QDir dir(translationsDir.isEmpty() ? QLibraryInfo::path(QLibraryInfo::TranslationsPath) : translationsDir);
    const QString locale = qtLocaleName(iso);

    for (const char *prefix : {"qtbase_", "qt_"}) {
        const QString path = dir.filePath(prefix + locale + ".qm");

        if (QFileInfo(path).isFile()) {
            return path;
        }
    }

    return QString();
}

bool setQtTranslation(const QString &iso)
{
    static QPointer<QTranslator> current;

    if (current) {
        QCoreApplication::removeTranslator(current);
        delete current;
    }

    const QString file = qtCatalogFile(iso);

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
