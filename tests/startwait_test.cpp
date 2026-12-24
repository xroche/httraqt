// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The test schedules a mirror one hour ahead, checks the waiting row and the title, then presses Stop.

#include <QProgressBar>
#include <QTime>
#include "wizardtest.h"
#include "ConfirmTab.h"
#include "ProgressTab.h"

using namespace wizard;

namespace
{
enum OwnStep { Countdown = MirrorStarted, WaitEnd, Done };

QByteArray serve(const QByteArray &)
{
    fail("the mirror did not wait for its start hour");
}

void setup(Page page)
{
    if (page == Confirm) {
        const QTime start = QTime::currentTime().addSecs(3600);
        ConfirmTab *confirm = static_cast<ConfirmTab *>(app->widgets[Confirm]);
        confirm->labelHH->setText(QString::number(start.hour()));
        confirm->labelMM->setText(QString::number(start.minute()));
        confirm->labelSS->setText(QString::number(qMax(start.second(), 1))); // 00:00:00 schedules nothing
    }
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, "startwait", setup);

    switch (step) {
    case Countdown: {
        const QString waiting = cTranslator::translate(_MIRRWAIT);
        const QString prefix = waiting.left(waiting.indexOf("%d"));
        const QString title = app->windowTitle();

        if (!title.startsWith(prefix)) {
            if (sinceStep.elapsed() > 20000) {
                fail("the title never shows the seconds left");
            }

            break;
        }

        const int left = title.mid(prefix.size()).section(' ', 0, 0).toInt();
        ProgressTab *progress = static_cast<ProgressTab *>(app->widgets[Progress]);
        QProgressBar *bar = static_cast<QProgressBar *>(progress->progressSheet->cellWidget(0, 1));

        if (left < 3000 || left > 3601) {
            fail("the title does not show about an hour left");
        }

        if (progress->progressSheet->isRowHidden(0) || bar->format() != cTranslator::translate(_WAITSPECHOUR)) {
            fail("the first row does not say the mirror waits for its start hour");
        }

        if (bar->maximum() < left || bar->maximum() > 3601 || bar->value() < 0 || bar->value() > bar->maximum() - left + 2) {
            fail("the bar does not count down the wait");
        }

        QTimer::singleShot(0, app, &HTTraQt::onStopAll);
        next();
        break;
    }

    case WaitEnd:
        if (sinceStep.elapsed() > 20000) {
            fail("Stop did not end the wait");
        }

        if (app->currentTab == Final) {
            next();
            qApp->exit();
        }

        break;

    default:
        break;
    }
}

int finish(const QString &)
{
    return step == Done ? 0 : 1;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "startwait", serve, tick, finish);
}
