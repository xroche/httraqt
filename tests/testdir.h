// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HTTRAQT_TESTS_TESTDIR_H
#define HTTRAQT_TESTS_TESTDIR_H

#include <QCoreApplication>
#include <QString>

/// Where may a test write its project folders? Under ctest, the run's own folder (run_home.cmake). Needs a QCoreApplication.
inline QString testDir()
{
    return qEnvironmentVariable("HTTRAQT_TEST_DIR", QCoreApplication::applicationDirPath());
}

#endif
