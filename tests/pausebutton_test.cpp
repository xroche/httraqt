// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The progress page's Pause button and Mirror > Pause transfer show and change one state.

#include <cstdio>
#include <QApplication>
#include <QShortcut>
#include <QStandardPaths>
#include "httraqt.h"
#include "buttonPanel.h"

namespace
{
int failures = 0;

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// Does @p b read @p text, with an Alt letter, and give the same accessible name?
bool reads(const QPushButton *b, const QString &text)
{
    QString plain = b->text();
    plain.remove('&');
    return plain == text && !QKeySequence::mnemonic(b->text()).isEmpty() && b->accessibleName() == text;
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    QPushButton *button = app.buttonsWidget->pauseButton;
    QAction *pause = app.pauseOptAct;

    expect(!button->isVisibleTo(&app) && button->text().isEmpty(), "the start page has no Pause button and no letter for it");

    // The progress page as activatePage() sets it, without starting a mirror.
    app.currentTab = HTTraQt::ProgressPage;
    app.buttonsWidget->onButtons(HTTraQt::ProgressPage);
    app.wizardMnemonics();
    pause->setEnabled(true);
    expect(button->isVisibleTo(&app), "the progress page shows the Pause button");
    expect(reads(button, "Pause"), "a running mirror shows Pause");
    expect(button->isEnabled(), "Pause is enabled with the menu item");

    pause->trigger(); // as the engine's own pause and the menu do
    expect(pause->isChecked() && app.pauseHeld, "the menu item pauses");
    expect(reads(button, "Resume"), "the button follows the menu item to Resume");

    button->click();
    expect(!pause->isChecked() && !app.pauseHeld, "the button resumes through the menu item");
    expect(reads(button, "Pause"), "a resumed mirror shows Pause");

    button->click();
    expect(pause->isChecked() && app.pauseHeld, "the button pauses through the menu item");
    pause->trigger();

    pause->setEnabled(false);
    expect(!button->isEnabled(), "Pause is disabled with the menu item");
    pause->setEnabled(true);
    expect(button->isEnabled(), "Pause is enabled again with the menu item");

    // One shortcut, on the menu item, which the main window handles on every page.
    expect(pause->shortcut() == QKeySequence(Qt::CTRL | Qt::Key_P) && pause->shortcutContext() == Qt::WindowShortcut
           && app.menuMirror->actions().contains(pause), "Pause transfer has Ctrl+P");
    int bound = 0;

    for (const QAction *a : app.findChildren<QAction *>()) {
        bound += a->shortcuts().contains(pause->shortcut());
    }

    for (const QShortcut *s : app.findChildren<QShortcut *>()) {
        bound += s->key() == pause->shortcut();
    }

    expect(bound == 1, "nothing else binds Ctrl+P");

    app.currentTab = HTTraQt::FinalPage;
    app.buttonsWidget->onButtons(HTTraQt::FinalPage);
    expect(!button->isVisibleTo(&app) && button->text().isEmpty(), "the final page has no Pause button");

    if (failures == 0) {
        std::printf("pausebutton: all checks passed\n");
    }

    return failures != 0;
}
