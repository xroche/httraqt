// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LINKLABEL_H
#define LINKLABEL_H

#include <QFocusEvent>
#include <QLabel>

/// A rich-text label that Tab enters on a link: its first link, or its last one on Shift+Tab.
class LinkLabel : public QLabel
{
    public:
        using QLabel::QLabel;

    protected:
        void focusInEvent(QFocusEvent *event) override
        {
            QLabel::focusInEvent(event);

            // QLabel enters with no link selected, so it shows no focus and Enter does nothing.
            if (event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason) {
                focusNextPrevChild(event->reason() == Qt::TabFocusReason);
            }
        }
};

#endif
