// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/usersettings.h"

#include <QtGlobal>

static const char legacyOrganization[] = "KarboSoft";

QSettings userSettings()
{
    return QSettings(QSettings::UserScope, settingsOrganization, settingsApplication);
}

bool copySettings(QSettings &from, QSettings &to)
{
    // System-wide and organization-wide keys are not the user's.
    from.setFallbacksEnabled(false);
    to.setFallbacksEnabled(false);

    if (!to.allKeys().isEmpty()) {
        return false;
    }

    const QStringList keys = from.allKeys();

    if (keys.isEmpty()) {
        return false;
    }

    for (const QString &key : keys) {
        to.setValue(key, from.value(key));
    }

    to.sync();

    if (to.status() != QSettings::NoError) {
        qWarning("Could not save the imported settings to %s", qPrintable(to.fileName()));
        return false;
    }

    return true;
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
    to.setFallbacksEnabled(false);

    if (!to.allKeys().isEmpty() || !legacyStoreExists()) {
        return;
    }

    QSettings from(QSettings::UserScope, legacyOrganization, settingsApplication);
    copySettings(from, to);
}
