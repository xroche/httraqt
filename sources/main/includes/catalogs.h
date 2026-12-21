// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef CATALOGS_H
#define CATALOGS_H

#include <QHash>
#include <QLocale>
#include <QString>
#include <QStringList>
#include <QVector>

/// One language of the menu. engineFile is the engine's catalog, utfFile HTTraQt's own; either may be empty.
struct LangCatalog {
    QString name;
    QString iso;
    QString fileBase;
    QString engineFile;
    QString utfFile;
};

/// Lists the engine catalogs of the first folder in @p engineDirs that has any,
/// then each lang/*.utf of @p utfDir: its file joins the engine catalog of the same base name, or else adds a language.
QVector<LangCatalog> listCatalogs(const QStringList &engineDirs, const QString &utfDir);

/// Returns the index of the catalog whose name or file base name is @p saved, or -1.
int findCatalog(const QVector<LangCatalog> &catalogs, const QString &saved);

/// Returns the index of the catalog for @p locale, or -1 when none fits.
int catalogForLocale(const QVector<LangCatalog> &catalogs, const QLocale &locale);

/// Reads an engine catalog: English text to translation, decoded and with WinHTTrack renamed HTTraQt.
/// Untranslated (empty) entries are left out.
QHash<QString, QString> readEnginePairs(const QString &file);

/// Decodes a catalog text: \n, \r\n, \t and \\ escapes, the HTML entities, the product name and the C:\ paths.
QString decodeCatalogText(const QString &s);

#endif
