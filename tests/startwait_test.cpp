// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Scheduled start countdown.

#include <QPushButton>
#include <QTime>
#include "wizardtest.h"
#include "ConfirmTab.h"
#include "ProgressTab.h"

using namespace wizard;

namespace
{
enum OwnStep { Countdown = MirrorStarted, Counting, WaitEnd, Done };

int firstLeft = -1;
int firstMaximum = -1;

// The title while the mirror waits, up to the seconds left.
QString waitingPrefix()
{
    const QString waiting = cTranslator::translate(_MIRRWAIT);
    return waiting.left(waiting.indexOf("%d"));
}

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
        QTableWidget *sheet = static_cast<ProgressTab *>(app->widgets[Progress])->progressSheet;
        sheet->setRowHidden(0, true); // as a previous mirror may leave it
        sheet->item(0, DESCR_COLUMN)->setText("receive");
        sheet->item(0, SIZE_COLUMN)->setText("1,00KiB");
        sheet->cellWidget(0, CANCEL_COLUMN)->findChild<QPushButton *>()->setHidden(false);
        sheet->item(0, CANCEL_COLUMN)->setData(Qt::AccessibleTextRole, "SKIP 1");
        app->StatsBuffer[0].sizeTotal = 1024; // as a previous mirror may leave it
    }
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, "startwait", setup);

    switch (step) {
    case Countdown:
    case Counting: {
        const QString prefix = waitingPrefix();
        const QString title = app->windowTitle();

        if (sinceStep.elapsed() > 20000) {
            fail(step == Countdown ? "the title never shows the seconds left" : "the countdown does not move");
        }

        if (!title.startsWith(prefix)) {
            break;
        }

        const int left = title.mid(prefix.size()).section(' ', 0, 0).toInt();
        ProgressTab *progress = static_cast<ProgressTab *>(app->widgets[Progress]);
        const QTableWidgetItem *bar = progress->progressSheet->item(0, PROGRESS_COLUMN);
        const int maximum = bar->data(BarMaximumRole).toInt();
        const auto cell = [progress](int column) {
            return progress->progressSheet->item(0, column)->text();
        };

        if (left < 3000 || left > 3601) {
            fail("the title does not show about an hour left");
        }

        if (progress->progressSheet->isRowHidden(0) || cell(FILENAME_COLUMN) != cTranslator::translate(_WAITSPECHOUR)) {
            fail("the first row does not say the mirror waits for its start hour");
        }

        if (!cell(DESCR_COLUMN).isEmpty() || !cell(SIZE_COLUMN).isEmpty()) {
            fail("the waiting row keeps an operation or a size");
        }

        QCoreApplication::processEvents(); // the view relayouts its cell widgets
        const QTableWidgetItem *skipCell = progress->progressSheet->item(0, CANCEL_COLUMN);

        if (progress->progressSheet->cellWidget(0, CANCEL_COLUMN)->findChild<QPushButton *>()->isVisible()
                || !skipCell->data(Qt::AccessibleTextRole).toString().isEmpty()) {
            fail("the waiting row shows a Skip button, which has no transfer to skip");
        }

        if (step == Countdown) {
            firstLeft = left;
            firstMaximum = maximum;
            next();
            break;
        }

        if (left > firstLeft - 2) {
            break;
        }

        if (maximum != firstMaximum || bar->data(BarValueRole).toInt() != maximum - left) {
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
            if (app->windowTitle().startsWith(waitingPrefix())) {
                fail("the end page keeps the waiting title");
            }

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
