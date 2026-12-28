// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// After a stopped mirror, a second mirror in the same window refreshes its progress and can be stopped.

#include <QLabel>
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

void setup(Page page)
{
    if (page == Confirm) {
        app->buttonsWidget->nextButton->setFocus(Qt::TabFocusReason); // the user tabbed to Finish

        if (app->focusWidget() != app->buttonsWidget->nextButton) {
            fail("Finish cannot take the focus");
        }
    }
}

// Is this round's mirror stoppable, with its progress page refreshed?
bool running()
{
    const ProgressTab *progress = static_cast<ProgressTab *>(app->widgets[Progress]);
    return app->currentTab == Progress && mirrorStoppable(app->global_opt, app->termine, app->soft_term_requested)
           && progress->l_process->text().endsWith(projects[round]);
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, projects[round], setup);

    if (step == Running && running()) {
        QWidget *tabs = app->widgets[Progress]->findChild<QTabWidget *>("tabWidget");

        // On Cancel, a second Enter after Finish would ask to stop the mirror.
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
