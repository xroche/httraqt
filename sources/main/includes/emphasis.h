// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef EMPHASIS_H
#define EMPHASIS_H

#include <QObject>

class QTimer;
class QWidget;

/// Blinks a widget's text between bold and normal for a few seconds, then holds it bold.
/// The text itself never changes, so a screen reader always finds it.
class Emphasis : public QObject
{
    public:
        /// Blinks @p target every @p interval ms for @p duration ms. @p target owns the object.
        Emphasis(QWidget *target, int interval, int duration = 5000);
        /// Starts the blink, unless the text is already blinking or held bold.
        void start();
        /// Gives the text its normal font back.
        void stop();
        /// Is the text blinking or held bold?
        bool isOn() const
        {
            return on;
        }
        /// Is the text still blinking?
        bool isBlinking() const;
        /// Grows the target's minimum size to fit its bold text, so the blink never moves the layout.
        void reserveBoldSize();

    private:
        void setBold(bool bold);

        QWidget *target;
        QTimer *timer;
        const int ticks;
        int ticksLeft = 0;
        bool on = false;
};

#endif
