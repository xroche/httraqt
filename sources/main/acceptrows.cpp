// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/acceptrows.h"

#include <httrack-library.h>

static const char *const acceptBrowsers[] = {"chrome", "firefox", "legacy"};

QVector<const char *> acceptRows()
{
    QVector<const char *> rows(1, nullptr);

    for (const char *const *k = hts_accept_kinds(); *k != nullptr; k++) {
        rows << *k;
    }

    return rows;
}

QString acceptProfileKey(const char *kind)
{
    if (kind == nullptr) {
        return "AcceptDefault";
    }

    const QString k = QString::fromLatin1(kind);
    return "Accept" + k.left(1).toUpper() + k.mid(1);
}

QStringList acceptChoices(const char *kind)
{
    QStringList choices;

    if (kind != nullptr) {
        for (const char *browser : acceptBrowsers) {
            const char *v = hts_accept_preset(browser, kind);

            if (v != nullptr && !choices.contains(QString::fromLatin1(v))) { // null: that browser has no value
                choices << QString::fromLatin1(v);
            }
        }
    }

    if (!choices.contains("*/*")) {
        choices << "*/*";
    }

    return choices;
}

QStringList acceptPresetBrowsers(const char *kind, const QString &value)
{
    QStringList found;

    if (kind == nullptr) {
        return found;
    }

    for (const char *browser : acceptBrowsers) {
        const char *v = hts_accept_preset(browser, kind);

        if (v != nullptr && value == QLatin1String(v)) {
            found << browser;
        }
    }

    return found;
}
