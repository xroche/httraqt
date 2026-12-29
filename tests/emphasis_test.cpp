// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>

#include "emphasis.h"
#include "check.h"

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const int interval = 50; // ms
    const int duration = 400; // ms

    QPushButton button("View error log");
    button.setMinimumHeight(40); // the form's own minimum
    button.show();
    QPushButton boldButton(button.text());
    QFont boldButtonFont = boldButton.font();
    boldButtonFont.setBold(true);
    boldButton.setFont(boldButtonFont);
    Emphasis emphasis(&button, interval, duration);

    emphasis.start();
    expect(emphasis.isOn() && emphasis.isBlinking() && button.font().bold(), "the blink starts bold");
    expect(button.minimumWidth() == boldButton.sizeHint().width() && button.minimumHeight() == 40, "the button keeps room for its bold text and its own minimum");
    expect(waitFor([&] { return !button.font().bold(); }) && waitFor([&] { return button.font().bold(); }), "the text turns normal and bold again");
    expect(button.text() == "View error log", "the blink never changes the text");

    QElapsedTimer clock;
    clock.start();
    expect(waitFor([&] { return !emphasis.isBlinking(); }), "the blink ends");
    expect(clock.elapsed() < duration && emphasis.isOn() && button.font().bold(), "the blink ends within its duration and holds the text bold");

    emphasis.start();
    expect(!emphasis.isBlinking() && button.font().bold(), "starting a held emphasis does not blink again");

    emphasis.stop();
    expect(!emphasis.isOn() && !button.font().bold() && button.minimumSize() == QSize(0, 40), "stop gives the normal font and the own minimum back");

    emphasis.start();
    expect(emphasis.isBlinking(), "a stopped emphasis blinks again on start");
    emphasis.stop();
    expect(!emphasis.isBlinking() && !button.font().bold(), "stop during the blink ends it with the normal font");

    // Find a width where the bold text of a word-wrapped label takes one more line.
    QLabel label("Paused (select [Mirror]/[Pause transfer] to continue)");
    label.setWordWrap(true);
    label.show();
    int width = label.sizeHint().width() / 2; // narrow enough to wrap
    QFont bold = label.font();
    bold.setBold(true);
    QLabel boldLabel(label.text());
    boldLabel.setWordWrap(true);
    boldLabel.setFont(bold);

    while (width > 10 && boldLabel.heightForWidth(width) == label.heightForWidth(width)) {
        width--;
    }

    const int normalHeight = label.heightForWidth(width);
    // Offscreen Windows has no font files, so bold may take no more room there.
    const bool boldTakesMoreLines = boldLabel.heightForWidth(width) > normalHeight;
    label.resize(width, normalHeight); // a free width, as a label in a layout has
    Emphasis wrapped(&label, interval, duration);
    wrapped.start();
    expect(label.minimumHeight() == boldLabel.heightForWidth(width) && (label.minimumHeight() > normalHeight || !boldTakesMoreLines) && label.minimumWidth() == 0,
           "a word-wrapped label keeps its width and gets room for its bold lines");
    wrapped.stop();
    expect(label.minimumHeight() == 0, "stop gives the label its own minimum back");

    return exitCode();
}
