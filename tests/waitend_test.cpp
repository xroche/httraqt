// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The engine's last wait call passes -1 seconds, which the title and the bar must not show.

#include <cstdio>
#include <QApplication>
#include <QTableWidgetItem>
#include <QStandardPaths>
#include "httraqt.h"
#include "htinterface.h"
#include "ProgressTab.h"

namespace
{
int failures = 0;

QString waitingTitle(int seconds)
{
    // No project was chosen, so the title ends with "[New project]".
    return QString(cTranslator::translate(_MIRRWAIT)).replace("%d", QString::number(seconds)) + " - [" + cTranslator::translate(_NEWPROJECT) + "]";
}

void expect(bool ok, const char *what, const QString &title, const QTableWidgetItem *bar)
{
    if (!ok) {
        std::printf("FAIL: %s (title \"%s\", bar %d of %d)\n", what, qPrintable(title), bar->data(BarValueRole).toInt(),
                    bar->data(BarMaximumRole).toInt());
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
    const QTableWidgetItem *bar = progress->progressSheet->item(0, PROGRESS_COLUMN);
    const auto value = [bar] {
        return bar->data(BarValueRole).toInt();
    };
    const auto maximum = [bar] {
        return bar->data(BarMaximumRole).toInt();
    };

    app.engine.newOpt();
    httrackp *opt = app.engine.opt();
    app.engine.ended = false;
    app.engine.resetInfo();
    t_hts_callbackarg carg{};
    carg.userdef = &app.engine;

    wrapper_loop(&carg, opt, NULL, 1, 0, 0, 0, 5, NULL);
    progress->inProcessRefresh();
    expect(app.windowTitle() == waitingTitle(5), "five seconds left", app.windowTitle(), bar);
    expect(maximum() == 5 && value() == 0, "the bar starts empty", app.windowTitle(), bar);

    wrapper_loop(&carg, opt, NULL, 1, 0, 0, 0, -1, NULL);
    progress->inProcessRefresh();
    expect(app.windowTitle() == waitingTitle(0), "the wait ends at zero seconds", app.windowTitle(), bar);
    expect(maximum() == 5 && value() == 5, "the bar ends full", app.windowTitle(), bar);

    app.engine.freeOpt();

    // A session with no window takes the countdown and the second Stop.
    EngineSession bare;
    t_hts_callbackarg bareArg{};
    bareArg.userdef = &bare;
    const bool counted = wrapper_loop(&bareArg, nullptr, nullptr, 1, 0, 0, 0, 7, nullptr) == 1 && bare.info.stat_time == 7
                         && bare.info.ft == 7;
    bare.abortRequested = true;

    if (!counted || wrapper_loop(&bareArg, nullptr, nullptr, 1, 0, 0, 0, 6, nullptr) != 0) {
        std::printf("FAIL: a session with no window takes the countdown and the second Stop\n");
        failures++;
    }

    if (failures == 0) {
        std::printf("waitend: all checks passed\n");
    }

    return failures != 0;
}
