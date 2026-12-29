// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QApplication>
#include <QElapsedTimer>
#include <QPushButton>

#include "emphasis.h"
#include "check.h"

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QPushButton button("View error log");
    button.show();
    const QSize normal = button.sizeHint();
    Emphasis emphasis(&button, 50, 400);

    emphasis.reserveBoldSize();
    expect(!button.font().bold() && button.minimumWidth() > normal.width(), "reserving fits the bold text and keeps the normal font");

    emphasis.start();
    expect(emphasis.isOn() && emphasis.isBlinking() && button.font().bold(), "the blink starts bold");
    expect(waitFor([&] { return !button.font().bold(); }) && waitFor([&] { return button.font().bold(); }), "the text turns normal and bold again");
    expect(button.text() == "View error log", "the blink never changes the text");

    QElapsedTimer clock;
    clock.start();
    expect(waitFor([&] { return !emphasis.isBlinking(); }), "the blink ends");
    expect(clock.elapsed() < 400 && emphasis.isOn() && button.font().bold(), "the blink ends within its duration and holds the text bold");

    emphasis.start();
    expect(!emphasis.isBlinking() && button.font().bold(), "starting a held emphasis does not blink again");

    emphasis.stop();
    expect(!emphasis.isOn() && !emphasis.isBlinking() && !button.font().bold(), "stop gives the normal font back");

    emphasis.start();
    expect(emphasis.isBlinking(), "a stopped emphasis blinks again on start");
    emphasis.stop();
    QApplication::processEvents();
    expect(!button.font().bold(), "stop during the blink leaves the normal font");

    return exitCode();
}
