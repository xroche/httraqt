// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The engine's last wait call passes -1 seconds, which the title and the bar must not show.

#include <cstdio>
#include <QApplication>
#include <QProgressBar>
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

void expect(bool ok, const char *what, const QString &title, const QProgressBar *bar)
{
    if (!ok) {
        std::printf("FAIL: %s (title \"%s\", bar %d of %d)\n", what, qPrintable(title), bar->value(), bar->maximum());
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
    QProgressBar *bar = static_cast<QProgressBar *>(progress->progressSheet->cellWidget(0, PROGRESS_COLUMN));

    httrackp *opt = hts_create_opt();
    app.global_opt = opt;
    app.termine = false;
    app.initSInfo();

    wrapper_loop(NULL, opt, NULL, 1, 0, 0, 0, 5, NULL);
    progress->inProcessRefresh();
    expect(app.windowTitle() == waitingTitle(5), "five seconds left", app.windowTitle(), bar);
    expect(bar->maximum() == 5 && bar->value() == 0, "the bar starts empty", app.windowTitle(), bar);

    wrapper_loop(NULL, opt, NULL, 1, 0, 0, 0, -1, NULL);
    progress->inProcessRefresh();
    expect(app.windowTitle() == waitingTitle(0), "the wait ends at zero seconds", app.windowTitle(), bar);
    expect(bar->maximum() == 5 && bar->value() == 5, "the bar ends full", app.windowTitle(), bar);

    app.global_opt = NULL;
    hts_free_opt(opt);

    if (failures == 0) {
        std::printf("waitend: all checks passed\n");
    }

    return failures != 0;
}
