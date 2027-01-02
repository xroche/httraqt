// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// After a stopped mirror, a second mirror in the same window refreshes its progress and can be stopped.

#include <QLabel>
#include <QPushButton>
#include "wizardtest.h"
#include <QTabWidget>
#include "ProgressTab.h"
#include "stoprequest.h"

using namespace wizard;

namespace
{
enum OwnStep { Running = MirrorStarted, WaitEnd };

const char *const projects[] = {"stopagain1", "stopagain2"};
int round = 0;
bool done = false;

// Each page links to the next one, so only a Stop ends the mirror.
QByteArray serve(const QByteArray &path)
{
    return "<html><a href=\"" + path + "x.html\">next</a></html>";
}

QTableWidget *transfers()
{
    return static_cast<ProgressTab *>(app->widgets[Progress])->progressSheet;
}

const QPushButton *skipButton(int row)
{
    return transfers()->cellWidget(row, CANCEL_COLUMN)->findChild<QPushButton *>();
}

void setup(Page page)
{
    if (page == Confirm && round == 1) {
        transfers()->item(0, FILENAME_COLUMN)->setToolTip("stale"); // the parse row keeps a tooltip a transfer left
        // setup() runs before the Start click is queued, so only the inner timer runs after it, before the first refresh.
        QTimer::singleShot(0, app, [] {
            QTimer::singleShot(0, app, [] {
                if (app->currentTab != Progress) {
                    fail("Start did not open the progress page");
                }

                for (int column = DESCR_COLUMN; column < CANCEL_COLUMN; column++) {
                    if (!transfers()->item(0, column)->text().isEmpty() || !transfers()->item(0, column)->toolTip().isEmpty()) {
                        fail("the second mirror starts with the first mirror's transfer");
                    }
                }

                if (!skipButton(0)->isHidden() || transfers()->item(0, PROGRESS_COLUMN)->data(Qt::AccessibleTextRole) != "0%"
                        || !transfers()->isRowHidden(1)) {
                    fail("the second mirror starts with the first mirror's Skip, bar or rows");
                }
            });
        });
    }

    if (page == Confirm) {
        app->buttonsWidget->nextButton->setFocus(Qt::TabFocusReason); // the user tabbed to Start

        if (app->focusWidget() != app->buttonsWidget->nextButton) {
            fail("Start cannot take the focus");
        }
    }
}

// Is this round's mirror stoppable, with its progress page refreshed?
bool running()
{
    const ProgressTab *progress = static_cast<ProgressTab *>(app->widgets[Progress]);
    return app->currentTab == Progress && mirrorStoppable(app->engine.opt(), app->engine.ended, app->engine.stopRequested)
           && progress->l_process->text().endsWith(projects[round]);
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, projects[round], setup);

    // Round 0 waits for row 0 to show its Skip, for round 1 to clear.
    if (step == Running && running() && (round == 1 || !skipButton(0)->isHidden())) {
        QWidget *tabs = app->widgets[Progress]->findChild<QTabWidget *>("tabWidget");

        // On Stop, a second Enter after Start would ask to stop the mirror.
        if (app->focusWidget() != tabs && !tabs->isAncestorOf(app->focusWidget())) {
            fail("the progress page did not focus its tabs");
        }

        app->onStopAll();
        next();
    } else if (step == WaitEnd && app->currentTab == Final) {
        if (round == 0) {
            round = 1;
            QTimer::singleShot(0, app->buttonsWidget->nextButton, &QAbstractButton::click); // Finish, back to the start page
            step = ClickStart;
            sinceStep.restart();
        } else {
            done = true;
            qApp->exit();
        }
    }
}

int finish(const QString &)
{
    return done ? 0 : 1;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "stopagain", serve, tick, finish);
}
