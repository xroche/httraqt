// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QAccessible>
#include <QString>
#include "announce.h"

void announce(QObject *source, const QString &text, bool urgent)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (source == nullptr || text.trimmed().isEmpty()) {
        return;
    }

    QAccessibleAnnouncementEvent event(source, text);
    event.setPoliteness(urgent ? QAccessible::AnnouncementPoliteness::Assertive : QAccessible::AnnouncementPoliteness::Polite);
    QAccessible::updateAccessibility(&event);
#else
    Q_UNUSED(source)
    Q_UNUSED(text)
    Q_UNUSED(urgent)
#endif
}
