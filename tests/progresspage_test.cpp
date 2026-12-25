// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// As in WinHTTrack, the progress page opens showing both the statistics and the current transfers.

#include <cstdio>
#include <QApplication>
#include <QStandardPaths>
#include "httraqt.h"
#include "ProgressTab.h"

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[4]);

    int failures = 0;

    if (!progress->l_saved->isVisibleTo(progress)) {
        std::printf("FAIL: the statistics are not shown\n");
        failures++;
    }

    if (!progress->progressSheet->isVisibleTo(progress)) {
        std::printf("FAIL: the current transfers are not shown\n");
        failures++;
    }

    if (failures == 0) {
        std::printf("progresspage: all checks passed\n");
    }

    return failures != 0;
}
