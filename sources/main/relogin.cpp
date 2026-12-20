// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QMutexLocker>
#include <QRegularExpression>
#include <QStringList>

#include "relogin.h"

// The engine's HTS_BUNDLE_SUFFIX, which is not in its public headers.
static const QString bundleSuffix = QStringLiteral("#httrack-bundle=");

bool reloginWanted(bool hasBundle, bool hitsLogin, bool looksLikeLogin, bool bot)
{
    return hasBundle && (hitsLogin || looksLikeLogin || bot);
}

QUrl reloginOpenUrl(const QString &url, const QString &location, bool bot)
{
    const QUrl base(url.contains("://") ? url : "http://" + url);

    if (bot || location.isEmpty()) {
        return base;
    }

    return base.resolved(QUrl(location));
}

QString reloginStartAddress(const QString &urls, const QString &name)
{
    if (name.isEmpty()) {
        return QString();
    }

    const QString suffix = bundleSuffix + name;

    for (const QString &word : urls.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
        if (word.endsWith(suffix)) {
            return word.left(word.size() - suffix.size());
        }
    }

    return QString();
}

void ReloginGate::reset()
{
    QMutexLocker lock(&mutex);
    spent.clear();
}

bool ReloginGate::claim(const QString &name)
{
    QMutexLocker lock(&mutex);

    if (spent.contains(name)) {
        return false;
    }

    spent.insert(name);
    return true;
}
