// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The first row's Skip button cancels the parse only when that row showed it at the last refresh.

#include <cstdio>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QMouseEvent>
#include <QPushButton>
#include <QResizeEvent>
#include <QStandardPaths>
#include "httraqt.h"
#include "ProgressTab.h"

namespace
{
int failures = 0;

// Switches @p app to @p language through its language menu.
void switchLanguage(HTTraQt *app, const QString &language)
{
    for (QAction *a : app->findChildren<QAction *>()) {
        if (a->actionGroup() != nullptr && a->data().toString() == language) {
            a->trigger();
        }
    }
}

void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[4]);
    QPushButton *skip = qobject_cast<QPushButton *>(progress->progressSheet->cellWidget(0, CANCEL_COLUMN));

    if (!skip) {
        std::printf("FAIL: the first row has no Skip button\n");
        return 1;
    }

    QPushButton *skip1 = qobject_cast<QPushButton *>(progress->progressSheet->cellWidget(1, CANCEL_COLUMN));
    expect(skip->text() == "SKIP" && skip1 && skip1->text() == "SKIP", "the skip buttons say SKIP, as in WinHTTrack");
    expect(skip->toolTip() == "Click to skip a link or stop parsing" && skip1->toolTip() == "Click to skip a link",
           "the skip tooltips are WinHTTrack's");
    expect(skip->palette().color(QPalette::ButtonText) == QApplication::palette(skip).color(QPalette::ButtonText)
           && skip1->palette().color(QPalette::ButtonText) == QApplication::palette(skip1).color(QPalette::ButtonText),
           "the skip text has the theme's button colour, which keeps its contrast");

    // The Russian SKIP is wider than the column sized for the English one.
    progress->resize(600, 400);
    QResizeEvent sized(progress->size(), QSize());
    QCoreApplication::sendEvent(progress, &sized);
    expect(progress->progressSheet->columnWidth(CANCEL_COLUMN) <= QPushButton(QString::fromUtf8("ПРОПУСТИТЬ")).sizeHint().width(),
           "the English column is narrower than the Russian button");
    switchLanguage(&app, "Russian");
    expect(skip->text() != "SKIP" && progress->progressSheet->columnWidth(CANCEL_COLUMN) > skip->sizeHint().width(),
           "the skip column fits the translated button");
    switchLanguage(&app, "English");

    httrackp *opt = hts_create_opt();
    app.global_opt = opt;
    app.termine = false;
    app.SInfo.refresh = 1;

    opt->state._hts_in_html_parsing = 1;
    progress->inProcessRefresh();
    skip->click();
    expect(opt->state._hts_cancel == 1, "Skip on the scanning row cancels the parse");

    opt->state._hts_cancel = 0;
    opt->state._hts_in_html_parsing = 0;
    app.StatsBuffer[0].strStatus = "receive";
    progress->inProcessRefresh();
    opt->state._hts_in_html_parsing = 1;
    skip->click();
    expect(opt->state._hts_cancel == 0, "Skip on a row that showed a transfer leaves a parse started since");

    opt->state._hts_in_html_parsing = 5;
    progress->inProcessRefresh();
    skip->click();
    expect(opt->state._hts_cancel == 0, "Skip during the start-time wait sets no cancel");

    // Skip acts on the release, as any button, so a press dragged off the button does nothing.
    opt->state._hts_cancel = 0;
    opt->state._hts_in_html_parsing = 1;
    app.clearStatsBuffer();
    progress->inProcessRefresh();
    const QPointF centre = QRectF(skip->rect()).center();
    QMouseEvent press(QEvent::MouseButtonPress, centre, skip->mapToGlobal(centre), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(skip, &press);
    expect(opt->state._hts_cancel == 0, "a press on Skip alone cancels nothing");
    QMouseEvent release(QEvent::MouseButtonRelease, centre, skip->mapToGlobal(centre), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(skip, &release);
    expect(opt->state._hts_cancel == 1, "a full click on Skip cancels the parse");

    app.global_opt = NULL;
    hts_free_opt(opt);

    if (failures == 0) {
        std::printf("skipbutton: all checks passed\n");
    }

    return failures != 0;
}
