// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/usersettings.h"

#include <algorithm>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtGlobal>
#include "includes/projectfiles.h"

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

static bool holdsProject(const QString &base)
{
    const QStringList names = QDir(base).entryList(QDir::Dirs | QDir::NoSymLinks | QDir::NoDotAndDotDot);
    return std::any_of(names.begin(), names.end(), [&base](const QString &name) {
        return isProjectDir(ProjectRef{base, name});
    });
}

// WebHTTrack writes only path= and lang= there, with CR LF line ends.
static QString httrackIniPath(const QString &home)
{
    QFile f(home + "/.httrack.ini");

    // A FIFO would block the start.
    if (!QFileInfo(f).isFile() || !f.open(QIODevice::ReadOnly)) {
        return QString();
    }

    const QByteArray text = f.read(64 * 1024).replace('\r', '\n');

    for (const QByteArray &line : text.split('\n')) {
        if (line.startsWith("path=")) {
            const QString path = QFile::decodeName(line.mid(5));
            return QDir::isAbsolutePath(path) ? QDir::cleanPath(path) : QString();
        }
    }

    return QString();
}

QString webHttrackWorkDir(const QString &home)
{
    for (const QString &dir : QStringList{httrackIniPath(home), home + "/websites"}) {
        if (!dir.isEmpty() && holdsProject(dir)) {
            return dir;
        }
    }

    return QString();
}

QString firstWorkDir()
{
#ifdef Q_OS_MACOS
    const QString old = webHttrackWorkDir(QDir::homePath()); // a user of the old HTTrack.app finds their projects

    if (!old.isEmpty()) {
        return old;
    }
#endif
    return defaultWorkDir();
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
