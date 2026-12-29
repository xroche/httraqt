// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QTimer>
#include <QWidget>

#include "includes/emphasis.h"

Emphasis::Emphasis(QWidget *target, int interval, int duration)
    : QObject(target), target(target), timer(new QTimer(this)), ownMinimum(target->minimumSize()), ticks(duration / interval)
{
    timer->setInterval(interval);
    connect(timer, &QTimer::timeout, this, [this] {
        if (--ticksLeft <= 0) { // a duration under one interval ends at the first tick
            timer->stop();
            setBold(true);
            return;
        }

        setBold(!this->target->font().bold());
    });
}


void Emphasis::start()
{
    reserveBoldSize();

    if (on) {
        return;
    }

    on = true;
    ticksLeft = ticks;
    setBold(true);
    timer->start();
}


void Emphasis::stop()
{
    on = false;
    timer->stop();
    setBold(false);
    target->setMinimumSize(ownMinimum);
}


bool Emphasis::isBlinking() const
{
    return timer->isActive();
}


void Emphasis::reserveBoldSize()
{
    const bool wasBold = target->font().bold();
    setBold(true);
    // A word-wrapped label keeps its width, but bold text can take more lines.
    const QSize bold = target->hasHeightForWidth() ? QSize(0, target->heightForWidth(target->width())) : target->sizeHint();
    target->setMinimumSize(bold.expandedTo(ownMinimum));
    setBold(wasBold);
}


void Emphasis::setBold(bool bold)
{
    QFont font = target->font();
    font.setBold(bold);
    target->setFont(font);
}
