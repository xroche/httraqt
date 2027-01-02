// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The progress page's Pause button and Mirror > Pause transfer show and change one state.

#include <QActionGroup>
#include <QApplication>
#include <QShortcut>
#include <QStandardPaths>
#include "httraqt.h"
#include "buttonPanel.h"
#include "check.h"

namespace
{
// Does @p b read @p text, with no Alt letter?
bool reads(const QPushButton *b, const QString &text)
{
    return b->text() == text;
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    QPushButton *button = app.buttonsWidget->pauseButton;
    QAction *pause = app.pauseOptAct;

    expect(!button->isVisibleTo(&app), "the start page has no Pause button");

    // Set up the progress page without starting a mirror.
    app.currentTab = HTTraQt::ProgressPage;
    app.buttonsWidget->onButtons(HTTraQt::ProgressPage);
    app.wizardMnemonics();
    expect(!button->isEnabled(), "Pause is disabled before a mirror runs");
    pause->setEnabled(true); // as a running mirror sets it
    expect(button->isVisibleTo(&app), "the progress page shows the Pause button");
    expect(reads(button, "Pause"), "a running mirror shows Pause");
    expect(button->toolTip().contains(pause->shortcut().toString(QKeySequence::NativeText)), "the tooltip names Ctrl+P");

    pause->trigger(); // as the engine's own pause and the menu do
    expect(pause->isChecked() && app.engine.pauseHeld, "the menu item pauses");
    expect(reads(button, "Resume"), "the button follows the menu item to Resume");

    button->click();
    expect(!pause->isChecked() && !app.engine.pauseHeld, "the button resumes through the menu item");
    expect(reads(button, "Pause"), "a resumed mirror shows Pause");

    button->click();
    expect(pause->isChecked() && app.engine.pauseHeld, "the button pauses through the menu item");
    pause->setChecked(false);
    expect(reads(button, "Pause"), "the button follows a state set without a trigger");
    pause->trigger();
    pause->trigger(); // running again

    pause->setEnabled(false);
    expect(!button->isEnabled(), "Pause is disabled with the menu item");
    pause->setEnabled(true);
    expect(button->isEnabled(), "Pause is enabled again with the menu item");

    // A second Ctrl+P binding would be ambiguous.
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
    expect(!button->isVisibleTo(&app), "the final page has no Pause button");

    // In German, Pause's letter was Stop's next choice.
    for (QActionGroup *group : app.findChildren<QActionGroup *>()) {
        for (QAction *a : group->actions()) {
            if (a->data().toString() == "Deutsch") {
                a->trigger();
            }
        }
    }

    app.currentTab = HTTraQt::ProgressPage;
    app.buttonsWidget->onButtons(HTTraQt::ProgressPage);
    app.wizardMnemonics();
    QPushButton *cancel = app.buttonsWidget->stopButton;
    QPushButton *help = app.buttonsWidget->helpButton;
    const QString cancelText = cancel->text();
    const QString helpText = help->text();
    expect(QString(cancelText).remove('&') == "Stopp", "the German catalog is loaded");
    expect(reads(button, "Anhalten"), "the German button reads Anhalten, with no Alt letter");
    pause->trigger();
    expect(reads(button, "Fortsetzen"), "the paused German button reads Fortsetzen, with no Alt letter");
    expect(cancel->text() == cancelText && help->text() == helpText, "pausing keeps Stop's and Help's Alt letters");
    pause->trigger();
    expect(cancel->text() == cancelText && help->text() == helpText, "resuming keeps Stop's and Help's Alt letters");
    return exitCode();
}
