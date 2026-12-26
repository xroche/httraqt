// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef RESOURCEDIRS_H
#define RESOURCEDIRS_H

#include <QString>
#include <QStringList>
#include <QUrl>

// The menus and dialogs open these help pages, written as "file#anchor".
inline constexpr char helpContentsPage[] = "index.html";
inline constexpr char helpGuidePage[] = "guide.html#qt";
inline constexpr char helpLoginPage[] = "login.html#httraqt";
inline constexpr char helpAcceptTopic[] = "opt-accept-headers"; // a guide section, for guideUrl()

/// Returns the folders that may hold the engine's help pages, the packaged copy first.
QStringList helpRoots(const QString &appDir);

/// Returns the folders that may hold the engine's language catalogs, the packaged copy first.
QStringList langRoots(const QString &appDir);

/// Makes langRoots() return @p roots, for tests. An empty list restores the built-in folders.
void setLangRoots(const QStringList &roots);

/// Returns the URL of help @p page, a file name with an optional "#anchor".
/// It is the first copy found in @p roots, or else the copy on www.httrack.com.
QUrl helpUrl(const QStringList &roots, const QString &page);

/// Returns the index.html of all projects in @p workDir, or an empty string when it does not exist.
QString browseIndex(const QString &workDir);

/// Returns the URL of guide section @p topic, in its Windows (#win/) form.
QUrl guideUrl(const QStringList &roots, const QString &topic);

/// Returns the guide section of wizard page @p page, from 0 (start) to 5 (done), or an empty string.
QString wizardHelpTopic(int page);

/// Returns the guide section of Options dialog tab @p tab, in the dialog's page order, or an empty string.
QString optionsHelpTopic(int tab);

/// Returns the guide sections of single options, which F1 on the option's control opens.
QStringList optionHelpTopics();

/// Returns every help "file#anchor" the app opens, so a test can check each one exists.
QStringList helpTargets();

#endif
