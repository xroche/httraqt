// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#ifndef CRASHREPORT_PLATFORM_H
#define CRASHREPORT_PLATFORM_H

// The part of crashreport.cpp that each system implements.

#include <QByteArray>
#include <QString>

namespace crashreport
{
/// The name CrashThread gave this thread, or nullptr.
extern thread_local const char *threadName;

/// The last engine assertion, empty if none. The handler only reads it.
extern char assertion[512];

/// Installs the handler. @p dir exists, and @p header is the report's first lines.
bool installPlatform(const QString &dir, const QByteArray &header);

/// Gives this thread a stack for the handler, and returns what threadLeave() frees (nullptr when there is none).
void *threadEnter();
void threadLeave(void *stack);
}

#endif
