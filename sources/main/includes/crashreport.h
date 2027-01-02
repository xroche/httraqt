// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#ifndef CRASHREPORT_H
#define CRASHREPORT_H

#include <QString>

/// Returns the report folder: HTTRAQT_CRASH_DIR if it is set, else "crash" in the application's local data folder.
QString crashReportDir();

/// Installs the crash handler, which writes one report per crash into crashReportDir(), and removes old reports.
/// Call it once, from the GUI thread, after the QApplication and its version exist.
/// Returns false when the folder cannot be made, and the program then runs without a handler.
bool installCrashHandler();

/// Names the current thread in a report, and gives it a stack for the handler. Keep it alive while the thread runs.
class CrashThread
{
    public:
        explicit CrashThread(const char *name);
        ~CrashThread();
        CrashThread(const CrashThread &) = delete;
        CrashThread &operator=(const CrashThread &) = delete;

    private:
        void *stack;
};

/// Test hook: crashes in the way @p kind names (segv, abort, assert, overflow, thread, and hang outside Windows). Returns only for an unknown kind.
void crashForTest(const QString &kind);

#endif
