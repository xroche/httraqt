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
char assertion[512] = "";
volatile sig_atomic_t hangForTest = 0;
}

namespace
{
const int keptReports = 10;

void onEngineError(const char *msg, const char *file, int line)
{
    // The folders can hold the user's name, and the cut below could leave part of one.
    for (const char *p = file; p != nullptr && *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') {
            file = p + 1;
        }
    }

    std::snprintf(crashreport::assertion, sizeof(crashreport::assertion), "%s at %s:%d", msg ? msg : "?",
                  file ? file : "?", line);
}

void *engineThreadEnter()
{
    crashreport::setThreadName("engine worker");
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

Q_NEVER_INLINE int overflow(int depth)
{
    volatile char block[4096];
    block[0] = char(depth);
    return (deeper ? overflow(depth + 1) : 0) + block[0];
}

[[noreturn]] void segv()
{
    // A write to read-only data faults, and UBSan does not stop it first as it would a null write.
    static const int readOnly = 0;
    *const_cast<volatile int *>(&readOnly) = 42;
    std::abort();
}
}

QString crashReportDir()
{
    QString dir = qEnvironmentVariable("HTTRAQT_CRASH_DIR");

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

    crashreport::setThreadName("main");
    hts_set_error_callback(onEngineError);
    hts_set_thread_hooks(engineThreadEnter, engineThreadLeave);
    return true;
}

CrashThread::CrashThread(const char *name) : stack(crashreport::threadEnter())
{
    crashreport::setThreadName(name);
}

CrashThread::~CrashThread()
{
    crashreport::setThreadName(nullptr);
    crashreport::threadLeave(stack);
}

void crashForTest(const QString &kind)
{
    if (kind == "segv") {
        segv();
    } else if (kind == "abort") {
        std::abort();
    } else if (kind == "assert") {
        // This is what the engine's assertf() does when it fails.
        if (htsErrorCallback cb = hts_get_error_callback()) {
            cb("crash test", __FILE__, __LINE__);
        }

        std::abort();
    } else if (kind == "hang") {
#ifndef _WIN32
        crashreport::hangForTest = 1;
        segv();
#endif
    } else if (kind == "overflow") {
        overflow(0);
    } else if (kind == "thread") {
        std::thread([] {
            CrashThread named("engine");
            segv();
        }).join();
    }
}
