// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QApplication>
#include <QDialog>
#include <QHelpEvent>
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

// Shows @p w's tooltip as a resting pointer would.
static void hover(QWidget *w)
{
    QHelpEvent help(QEvent::ToolTip, QPoint(5, 5), w->mapToGlobal(QPoint(5, 5)));
    QApplication::sendEvent(w, &help);
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setStyle(QStyleFactory::create("Fusion"));

    expect(qAbs(contrastRatio(Qt::black, Qt::white) - 21) < 0.01 && contrastRatio(Qt::red, Qt::red) == 1, "contrast spans 1 to 21");
    const QColor light = readablePlaceholder(Qt::black, Qt::white);
    const QColor lighter(light.red() + 1, light.green() + 1, light.blue() + 1);
    expect(contrastRatio(light, Qt::white) >= 4.5 && contrastRatio(lighter, Qt::white) < 4.5, "the light placeholder is the palest grey that passes");
    const QColor dark = readablePlaceholder(Qt::white, QColor(0x2a, 0x2a, 0x2a));
    expect(contrastRatio(dark, QColor(0x2a, 0x2a, 0x2a)) >= 4.5 && dark.lightness() < 255, "the dark placeholder passes and is not the text colour");
    expect(readablePlaceholder(QColor(0x80, 0x80, 0x80), Qt::white) == QColor(0x80, 0x80, 0x80), "weak text gives the text colour");

    expect(!placeholderReadable(), "control: Fusion's own placeholder fails 4.5:1");
    new ReadableHelp;
    expect(placeholderReadable(), "the light placeholder reaches 4.5:1");

    QPalette night = QApplication::palette();
    night.setColor(QPalette::Text, Qt::white);
    night.setColor(QPalette::Base, QColor(0x2a, 0x2a, 0x2a));
    night.setColor(QPalette::PlaceholderText, QColor(0x55, 0x55, 0x55));
    QApplication::setPalette(night);
    expect(placeholderReadable(), "a dark palette gets a readable placeholder");
    expect(QApplication::palette().color(QPalette::Base) == QColor(0x2a, 0x2a, 0x2a), "the dark palette keeps its base");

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

    QTest::keyClick(&edit, Qt::Key_Escape);
    expect(dialog.isVisible(), "Escape on a tooltip keeps the dialog open");
    expect(waitFor([] { return !QToolTip::isVisible(); }), "Escape hides the tooltip");
    QTest::keyClick(&edit, Qt::Key_Escape);
    expect(!dialog.isVisible(), "the next Escape closes the dialog");

    QWidget window;
    QVBoxLayout windowLayout(&window);
    QLineEdit field;
    field.setToolTip("Help for the field");
    windowLayout.addWidget(&field);
    int stops = 0;
    QShortcut stop(QKeySequence(Qt::Key_Escape), &window);
    QObject::connect(&stop, &QShortcut::activated, &window, [&stops] { stops++; });
    window.show();
    window.activateWindow();
    expect(QTest::qWaitForWindowActive(&window), "the window is active");
    field.setFocus();
    hover(&field);
    expect(QToolTip::isVisible(), "the tooltip shows in the window");
    QTest::keyClick(&field, Qt::Key_Escape);
    expect(stops == 0, "Escape on a tooltip does not press the Escape shortcut");
    expect(waitFor([] { return !QToolTip::isVisible(); }), "Escape hides the window's tooltip");
    QTest::keyClick(&field, Qt::Key_Escape);
    expect(stops == 1, "the next Escape presses the shortcut");

    return exitCode();
}
