// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QTCATALOG_H
#define QTCATALOG_H

#include <QLibraryInfo>
#include <QString>

/// Returns the locale name Qt's translation files use for the engine catalog language @p iso.
QString qtLocaleName(const QString &iso);

/// Returns the path of Qt's translation for @p iso in @p dir: qtbase_<locale>.qm, else the qt_<locale>.qm
/// that windeployqt writes, else an empty string.
QString qtCatalogFile(const QString &iso, const QString &dir);

/// Replaces the application's Qt translation with the one for @p iso, so standard buttons and dialogs follow
/// the GUI language. Without a file, Qt's texts stay English. Returns true when a translation is installed.
/// Call from the GUI thread while the QCoreApplication exists.
bool setQtTranslation(const QString &iso,
                      const QString &dir = QLibraryInfo::path(QLibraryInfo::TranslationsPath));

#endif
