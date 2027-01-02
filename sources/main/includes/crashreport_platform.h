// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#ifndef CRASHREPORT_PLATFORM_H
#define CRASHREPORT_PLATFORM_H

// Each system implements these for crashreport.cpp.

#include <QByteArray>
#include <QString>

namespace crashreport
{
/// Holds the last engine assertion, or an empty string. The handler only reads it.
extern char assertion[512];
/// Test hook: makes the POSIX handler hang where finding names can hang, so its alarm must end the process.
extern volatile bool hangForTest;

/// Installs the handler. @p dir exists, and @p header starts each report.
bool installPlatform(const QString &dir, const QByteArray &header);

/// Names this thread in a report. @p name must live as long as the thread.
void setThreadName(const char *name);

/// Gives this thread a stack for the handler, and returns what threadLeave() frees (nullptr when there is none).
void *threadEnter();
void threadLeave(void *stack);
}

#endif
