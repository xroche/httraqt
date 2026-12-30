// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef READABLEHELP_H
#define READABLEHELP_H

#include <QColor>
#include <QObject>

/// Returns the WCAG contrast ratio of two opaque colours, from 1 to 21.
double contrastRatio(const QColor &a, const QColor &b);

/// Returns the colour between @p base and @p text that is nearest to @p base and still has 4.5:1 contrast with it.
/// Returns @p text if even @p text has less.
QColor readablePlaceholder(const QColor &text, const QColor &base);

/// An application event filter that keeps tooltips and placeholder text readable.
/// A tooltip stays until the pointer leaves, Escape hides it without reaching the window under it,
/// and the placeholder colour follows each palette change.
class ReadableHelp : public QObject
{
    public:
        /// Installs itself on the application and sets the placeholder colour. The application owns it.
        ReadableHelp();

    protected:
        bool eventFilter(QObject *obj, QEvent *event) override;

    private:
        bool eatEscape = false; ///< the next Escape press only hid a tooltip
};

#endif
