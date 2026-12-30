// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef TABSTOP_H
#define TABSTOP_H

#include <QWidget>

// The widget Tab moves to from @p from, as QWidget::focusNextPrevChild picks it.
inline QWidget *nextTabStop(QWidget *from)
{
    for (QWidget *w = from->nextInFocusChain(); w != nullptr && w != from; w = w->nextInFocusChain()) {
        if (w->isVisibleTo(from->window()) && w->isEnabled() && (w->focusPolicy() & Qt::TabFocus)) {
            return w;
        }
    }

    return nullptr;
}

#endif
