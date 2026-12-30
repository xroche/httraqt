// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QTCATALOG_H
#define QTCATALOG_H

#include <QLocale>
#include <QString>

/// Returns the locale name Qt's translation files use for the engine catalog language @p iso.
QString qtLocaleName(const QString &iso);

/// Returns the locale for the GUI language @p iso: @p system when it speaks that language, so its regional formats stay.
QLocale uiLocale(const QString &iso, const QLocale &system);

/// Makes setQtTranslation() read @p dir rather than Qt's translations folder. An empty @p dir restores Qt's folder.
void setQtTranslationsDir(const QString &dir);

/// Replaces the application's Qt translation with the one for @p iso, so standard buttons and dialogs follow
/// the GUI language. It reads qtbase_<locale>.qm, else the qt_<locale>.qm that windeployqt writes.
/// Without a file, Qt's texts stay English. Returns true when a translation is installed.
/// Call from the GUI thread while the QCoreApplication exists.
bool setQtTranslation(const QString &iso);

#endif
