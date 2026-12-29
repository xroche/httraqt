// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QTimer>
#include <QWidget>

#include "includes/emphasis.h"

Emphasis::Emphasis(QWidget *target, int interval, int duration)
    : QObject(target), target(target), timer(new QTimer(this)), ticks(duration / interval)
{
    timer->setInterval(interval);
    connect(timer, &QTimer::timeout, this, [this] {
        if (--ticksLeft <= 0) {
            timer->stop();
            setBold(true);
            return;
        }

        setBold(!this->target->font().bold());
    });
}


void Emphasis::start()
{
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
}


bool Emphasis::isBlinking() const
{
    return timer->isActive();
}


void Emphasis::reserveBoldSize()
{
    const bool bold = target->font().bold();
    setBold(true);
    target->setMinimumSize(target->sizeHint().expandedTo(target->minimumSize()));
    setBold(bold);
}


void Emphasis::setBold(bool bold)
{
    QFont font = target->font();
    font.setBold(bold);
    target->setFont(font);
}
