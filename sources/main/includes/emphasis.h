// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef EMPHASIS_H
#define EMPHASIS_H

#include <QObject>
#include <QSize>

class QTimer;
class QWidget;

/// Blinks a widget's text between bold and normal for a few seconds, then holds it bold.
/// The text itself never changes, so a screen reader always finds it.
class Emphasis : public QObject
{
    public:
        /// Sets a blink of @p duration ms with a phase every @p interval ms. @p widget owns the object.
        Emphasis(QWidget *widget, int interval, int duration = 5000);
        /// Starts the blink unless the text is on, and sizes the target for its bold text.
        /// Call it again after the text changes.
        void start();
        /// Gives the text its normal font and the target its own minimum size back.
        void stop();
        /// Is the text blinking or held bold?
        bool isOn() const
        {
            return on;
        }
        /// Is the text still blinking?
        bool isBlinking() const;
    private:
        void setBold(bool bold);
        /// Fits the target's minimum size to its bold text, so the blink never moves the layout.
        void reserveBoldSize();

        QWidget *target;
        QTimer *timer;
        const QSize ownMinimum; ///< the target's minimum size before any reserve
        const int ticks;
        int ticksLeft = 0;
        bool on = false;
};

#endif
