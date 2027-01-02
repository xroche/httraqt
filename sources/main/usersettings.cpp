// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/usersettings.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtGlobal>

static const char legacyOrganization[] = "KarboSoft";
static const char legacyImportedKey[] = "LegacySettingsImported";

QSettings userSettings()
{
    // The Windows registry ignores a test's HOME, so each ctest run gets its own key there (run_home.cmake).
    if (QStandardPaths::isTestModeEnabled()) {
        QString name = QString(settingsApplication) + "-test";
        const QString run = QFileInfo(qEnvironmentVariable("HTTRAQT_TEST_DIR")).fileName();

        if (!run.isEmpty()) {
            name += "-" + run;
        }

        return QSettings(QSettings::UserScope, settingsOrganization, name);
    }

    return QSettings(QSettings::UserScope, settingsOrganization, settingsApplication);
}

QString defaultWorkDir()
{
#if defined(Q_OS_MACOS)
    return QDir::homePath() + "/Documents/My Web Sites"; // from HOME, so tests never touch the real Documents
#elif defined(Q_OS_WIN)
    return QDir::homePath() + "/My Web Sites";
#else
    return QDir::homePath() + "/websites";
#endif
}

bool copySettings(QSettings *from, QSettings &to)
{
    // System-wide and organization-wide keys are not the user's.
    to.setFallbacksEnabled(false);

    // macOS writes its own keys here, so test a marker.
    if (to.contains(legacyImportedKey)) {
        return false;
    }

    QStringList keys;

    if (from != nullptr) {
        from->setFallbacksEnabled(false);
        keys = from->allKeys();
    }

    for (const QString &key : keys) {
        to.setValue(key, from->value(key));
    }

    to.setValue(legacyImportedKey, true);
    to.sync();

    if (to.status() != QSettings::NoError) {
        qWarning("Could not save the imported settings to %s", qPrintable(to.fileName()));
        return false;
    }

    return !keys.isEmpty();
}

// Opening a registry store creates its key, so look for the old one first.
static bool legacyStoreExists()
{
#ifdef Q_OS_WIN
    QSettings software("HKEY_CURRENT_USER\\Software", QSettings::NativeFormat);

    if (!software.childGroups().contains(legacyOrganization)) {
        return false;
    }

    software.beginGroup(legacyOrganization);
    return software.childGroups().contains(settingsApplication);
#else
    return true;
#endif
}

void importLegacySettings()
{
    QSettings to = userSettings();

    if (!legacyStoreExists()) {
        copySettings(nullptr, to);
        return;
    }

    QSettings from(QSettings::UserScope, legacyOrganization, settingsApplication);
    copySettings(&from, to);
}
