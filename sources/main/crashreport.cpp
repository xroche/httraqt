// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>
#include <QSysInfo>
#include <httrack-library.h>
#include "includes/crashreport.h"
#include "includes/crashreport_platform.h"

namespace crashreport
{
thread_local const char *threadName = nullptr;
char assertion[512] = "";
}

namespace
{
const int keptReports = 10;

htsErrorCallback previousCallback = nullptr;

void onEngineError(const char *msg, const char *file, int line)
{
    std::snprintf(crashreport::assertion, sizeof(crashreport::assertion), "%s at %s:%d", msg ? msg : "?",
                  file ? file : "?", line);

    if (previousCallback != nullptr) {
        previousCallback(msg, file, line);
    }
}

void *engineThreadEnter()
{
    crashreport::threadName = "engine worker";
    return crashreport::threadEnter();
}

void engineThreadLeave(void *stack)
{
    crashreport::threadLeave(stack);
}

void removeOldReports(const QString &dir)
{
    // The names start with the time, so the oldest sort first.
    QDir d(dir);
    const QStringList reports = d.entryList({"crash-*.txt"}, QDir::Files, QDir::Name);

    for (qsizetype i = 0; i + keptReports < reports.size(); i++) {
        d.remove(reports[i]);
        d.remove(reports[i].chopped(4) + ".dmp");
    }
}

volatile bool deeper = true;

/// Recurses until the stack runs out.
Q_NEVER_INLINE int overflow(int depth)
{
    volatile char block[4096];
    block[0] = char(depth);
    return (deeper ? overflow(depth + 1) : 0) + block[0];
}

[[noreturn]] void segv()
{
    // Not null, which UBSan would stop first, but in the unmapped first page.
    volatile uintptr_t unmapped = 64;
    *reinterpret_cast<volatile int *>(unmapped) = 42;
    std::abort();
}
}

QString crashReportDir()
{
    const QString dir = qEnvironmentVariable("HTTRAQT_CRASH_DIR");

    if (!dir.isEmpty()) {
        return dir;
    }

    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/crash";
}

bool installCrashHandler()
{
    const QString dir = crashReportDir();

    if (!QDir().mkpath(dir)) {
        return false;
    }

    removeOldReports(dir);
    const QByteArray header = "HTTraQt " + QCoreApplication::applicationVersion().toUtf8() + "\nQt: " + qVersion()
                              + "\nSystem: " + QSysInfo::prettyProductName().toUtf8() + ", "
                              + QSysInfo::currentCpuArchitecture().toUtf8() + "\n";

    if (!crashreport::installPlatform(dir, header)) {
        return false;
    }

    crashreport::threadName = "main";
    previousCallback = hts_get_error_callback();
    hts_set_error_callback(onEngineError);
    hts_set_thread_hooks(engineThreadEnter, engineThreadLeave);
    return true;
}

CrashThread::CrashThread(const char *name) : stack(crashreport::threadEnter())
{
    crashreport::threadName = name;
}

CrashThread::~CrashThread()
{
    crashreport::threadName = nullptr;
    crashreport::threadLeave(stack);
}

void crashForTest(const QString &kind)
{
    if (kind == "segv") {
        segv();
    } else if (kind == "abort") {
        std::abort();
    } else if (kind == "assert") {
        // What the engine's assertf() does on a failure.
        if (htsErrorCallback cb = hts_get_error_callback()) {
            cb("crash test", "crashreport.cpp", __LINE__);
        }

        std::abort();
    } else if (kind == "overflow") {
        overflow(0);
    } else if (kind == "thread") {
        std::thread([] {
            CrashThread named("engine");
            segv();
        }).join();
    }
}
