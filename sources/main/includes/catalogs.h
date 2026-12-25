// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef CATALOGS_H
#define CATALOGS_H

#include <QHash>
#include <QLocale>
#include <QString>
#include <QStringList>
#include <QVector>

/// One language of the menu, read from an engine catalog.
struct LangCatalog {
    QString name; // LANGUAGE_NAME, shown in the menu
    QString iso;
    QString fileBase; // the catalog's file name without extension, saved as the LANGUAGE setting
    QString engineFile;
};

/// Lists the engine catalogs of the first folder in @p engineDirs that has any.
QVector<LangCatalog> listCatalogs(const QStringList &engineDirs);

/// Returns the index of the catalog whose file base name or menu name is @p saved, or -1.
int findCatalog(const QVector<LangCatalog> &catalogs, const QString &saved);

/// Returns the index of the catalog for @p locale, or -1 when none fits.
int catalogForLocale(const QVector<LangCatalog> &catalogs, const QLocale &locale);

/// Returns the catalog to load: the saved one, else the one for @p locale, else English, else -1.
int pickCatalog(const QVector<LangCatalog> &catalogs, const QString &saved, const QLocale &locale);

/// Reads an engine catalog into a map from decoded English text to decoded translation.
/// Blank translations are left out.
QHash<QString, QString> readEnginePairs(const QString &file);

/// Decodes a catalog text: \n, \r\n, \t and \\ escapes, the HTML entities, the product name and the C:\ paths.
QString decodeCatalogText(const QString &s);

/// Returns @p text with the button name in brackets set to @p newName.
/// With no brackets, the first word starting with @p oldName, or else "Cancel", is replaced instead.
QString renameButton(const QString &text, const QString &oldName, const QString &newName);

#endif
