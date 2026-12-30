// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ANNOUNCE_H
#define ANNOUNCE_H

class QObject;
class QString;

/// Asks screen readers to read @p text without moving the focus. An @p urgent text interrupts what they read.
/// @p source is the widget that shows the text. Qt before 6.8 has no way to do this, so there it does nothing.
void announce(QObject *source, const QString &text, bool urgent = false);

#endif
