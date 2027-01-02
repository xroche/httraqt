// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QApplication>
#include <QDialog>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <QShortcut>
#include <QStyleFactory>
#include <QTest>
#include <QToolTip>
#include <QVBoxLayout>

#include "readablehelp.h"
#include "check.h"

// Returns @p fg drawn over @p bg, because Qt's own placeholder is the text colour at half alpha.
static QColor over(const QColor &fg, const QColor &bg)
{
    const double a = fg.alphaF();
    return QColor::fromRgbF(fg.redF() * a + bg.redF() * (1 - a), fg.greenF() * a + bg.greenF() * (1 - a), fg.blueF() * a + bg.blueF() * (1 - a));
}

static bool placeholderReadable()
{
    const QPalette pal = QApplication::palette();
    bool ok = true;

    for (const QPalette::ColorGroup g : {QPalette::Active, QPalette::Inactive}) {
        const QColor base = pal.color(g, QPalette::Base);
        ok = ok && contrastRatio(over(pal.color(g, QPalette::PlaceholderText), base), base) >= 4.5;
    }

    return ok;
}

// Do both link colours have 4.5:1 on the window and the base, active or not?
static bool linksReadable()
{
    const QPalette pal = QApplication::palette();
    bool ok = true;

    for (const QPalette::ColorGroup g : {QPalette::Active, QPalette::Inactive}) {
        for (const QPalette::ColorRole r : {QPalette::Link, QPalette::LinkVisited}) {
            ok = ok && contrastRatio(pal.color(g, r), pal.color(g, QPalette::Window)) >= 4.5 && contrastRatio(pal.color(g, r), pal.color(g, QPalette::Base)) >= 4.5;
        }
    }

    return ok;
}

// Shows @p w's tooltip as a resting pointer would.
static void hover(QWidget *w)
{
    QHelpEvent help(QEvent::ToolTip, QPoint(5, 5), w->mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(w, &help);
}

// Checks the placeholder colour, and installs the filter that the later checks need.
static void placeholderColour()
{
    expect(qAbs(contrastRatio(Qt::black, Qt::white) - 21) < 0.01 && contrastRatio(Qt::red, Qt::red) == 1, "contrast spans 1 to 21");
    const QColor light = readablePlaceholder(Qt::black, Qt::white);
    const QColor paler(light.red() + 1, light.green() + 1, light.blue() + 1);
    expect(contrastRatio(light, Qt::white) >= 4.5 && contrastRatio(paler, Qt::white) < 4.5, "the light placeholder is the palest grey that passes");
    expect(light == QColor(0x76, 0x76, 0x76), "the light placeholder is #767676, the WCAG grey on white");
    const QColor night(0x2a, 0x2a, 0x2a);
    const QColor dark = readablePlaceholder(Qt::white, night);
    expect(contrastRatio(dark, night) >= 4.5 && dark.lightness() < 255, "the dark placeholder passes and is not the text colour");
    expect(readablePlaceholder(QColor(0x80, 0x80, 0x80), Qt::white) == QColor(0x80, 0x80, 0x80), "weak text gives the text colour");

    // Dark Fusion: the highlight blue as link, on its window and base.
    const QColor blue(48, 140, 198), window(50, 50, 50), base(35, 35, 35);
    const QColor link = readableLink(blue, QColor(240, 240, 240), window, base);
    expect(contrastRatio(blue, window) < 4.5, "control: the dark Fusion link fails 4.5:1");
    expect(contrastRatio(link, window) >= 4.5 && contrastRatio(link, base) >= 4.5 && link.blue() > link.red(), "the dark link passes on both backgrounds and stays blue");
    expect(readableLink(Qt::blue, Qt::black, Qt::white, Qt::white) == QColor(Qt::blue), "a readable link keeps its colour");
    const QColor sky(0x80, 0xa0, 0xff), grey(0x5a, 0x5a, 0x5a);
    expect(contrastRatio(sky, Qt::black) >= 4.5 && contrastRatio(sky, grey) < 4.5, "control: the sky link passes on black, not on grey");
    expect(contrastRatio(readableLink(sky, Qt::white, Qt::black, grey), grey) >= 4.5, "a link that fails only on the base is changed");

    expect(!placeholderReadable(), "control: Fusion's own placeholder fails 4.5:1");
    installReadableHelp();
    expect(placeholderReadable(), "the light placeholder reaches 4.5:1");

    QPalette pal = QApplication::palette();
    pal.setColor(QPalette::Text, Qt::white);
    pal.setColor(QPalette::Base, night);
    pal.setColor(QPalette::PlaceholderText, QColor(0x55, 0x55, 0x55));
    pal.setColor(QPalette::Window, QColor(50, 50, 50));
    pal.setColor(QPalette::Link, blue);
    pal.setColor(QPalette::LinkVisited, blue);
    QApplication::setPalette(pal);
    expect(placeholderReadable(), "a dark palette gets a readable placeholder");
    expect(linksReadable(), "a dark palette gets readable links, active or not");
    expect(QApplication::palette().color(QPalette::Base) == night, "the dark palette keeps its base");
}

// Does Escape on a tooltip in a dialog hide only the tooltip, and does the tooltip stay up?
static void dialogEscape()
{
    QDialog dialog;
    QVBoxLayout layout(&dialog);
    QLineEdit edit;
    edit.setToolTip("Help for the field");
    QLineEdit timed;
    timed.setToolTip("Timed help");
    timed.setToolTipDuration(500);
    layout.addWidget(&edit);
    layout.addWidget(&timed);
    dialog.show();
    dialog.activateWindow();
    expect(QTest::qWaitForWindowActive(&dialog), "the dialog is active");
    edit.setFocus();

    hover(&timed);
    expect(timed.toolTipDuration() == 500, "a set duration is kept");
    hover(&edit);
    expect(QToolTip::isVisible() && QToolTip::text() == "Help for the field", "the tooltip shows");
    expect(edit.toolTipDuration() >= 3600 * 1000, "the tooltip stays more than an hour");
    QTest::keyClick(&edit, Qt::Key_A);
    expect(edit.text() == "a", "another key on a tooltip reaches the field");

    hover(&edit);
    expect(QToolTip::isVisible(), "the tooltip shows again");
    QKeyEvent override(QEvent::ShortcutOverride, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&edit, &override); // with no key press after it
    QTest::keyClick(&edit, Qt::Key_B);
    expect(edit.text() == "ab", "a key after an Escape override with no press reaches the field");

    hover(&edit);

    QTest::keyClick(&edit, Qt::Key_Escape);
    expect(dialog.isVisible() && !QToolTip::isVisible(), "Escape on a tooltip hides it and keeps the dialog open");
    QTest::keyClick(&edit, Qt::Key_Escape);
    expect(!dialog.isVisible(), "an Escape right after closes the dialog");
}

// Does Escape on a tooltip, sent to the window as the platform does, leave the window's Escape shortcut alone?
static void shortcutEscape()
{
    QWidget window;
    QVBoxLayout layout(&window);
    QLineEdit field;
    field.setToolTip("Help for the field");
    layout.addWidget(&field);
    int stops = 0;
    QShortcut stop(QKeySequence(Qt::Key_Escape), &window);
    QObject::connect(&stop, &QShortcut::activated, &window, [&stops] { stops++; });
    int refreshes = 0;
    QShortcut refresh(QKeySequence(Qt::Key_F5), &window);
    QObject::connect(&refresh, &QShortcut::activated, &window, [&refreshes] { refreshes++; });
    window.show();
    window.activateWindow();
    expect(QTest::qWaitForWindowActive(&window), "the window is active");
    field.setFocus();

    hover(&field);
    QTest::keyClick(window.windowHandle(), Qt::Key_F5);
    expect(refreshes == 1, "another shortcut works on a tooltip");

    hover(&field);
    expect(QToolTip::isVisible(), "the tooltip shows in the window");
    QTest::keyClick(window.windowHandle(), Qt::Key_Escape);
    expect(stops == 0 && !QToolTip::isVisible(), "Escape on a tooltip hides it and does not press the shortcut");
    QTest::keyClick(window.windowHandle(), Qt::Key_Escape);
    expect(stops == 1, "the next Escape presses the shortcut");
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setStyle(QStyleFactory::create("Fusion"));
    placeholderColour();
    dialogEscape();
    shortcutEscape();
    return exitCode();
}
