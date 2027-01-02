// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

// The handler runs in a damaged process, so its own code does not allocate, and a thread started at install writes the minidump.

#include <atomic>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <windows.h>
#include <dbghelp.h>
#include <QDir>
#include "includes/crashreport_platform.h"

namespace
{
wchar_t dirPath[MAX_PATH];
char header[1024];
// The first crashing thread claims the report, because the static buffers below allow one writer.
std::atomic<bool> reportClaimed{false};
thread_local const char *threadName = nullptr;
LPTOP_LEVEL_EXCEPTION_FILTER previousFilter = nullptr;

// writeReport() fills these, then sets dumpRequested. A null dumpRequested means there is no dump thread.
HANDLE dumpRequested = nullptr;
HANDLE dumpThreadHandle = nullptr;
HANDLE dumpDone = nullptr;
HANDLE dumpFile = INVALID_HANDLE_VALUE;
MINIDUMP_EXCEPTION_INFORMATION dumpException;
bool dumpHasException = false;

DWORD WINAPI dumpThread(void *)
{
    WaitForSingleObject(dumpRequested, INFINITE);
    // MiniDumpNormal keeps the stacks, not the heap, so the file stays small.
    MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dumpFile, MiniDumpNormal,
                      dumpHasException ? &dumpException : nullptr, nullptr, nullptr);
    SetEvent(dumpDone);
    return 0;
}

void put(HANDLE f, const char *s)
{
    DWORD written = 0;
    WriteFile(f, s, DWORD(strlen(s)), &written, nullptr);
}

/// Writes "MODULE+0xOFFSET" for @p address, or the raw address.
void putAddress(HANDLE f, const void *address)
{
    static char line[MAX_PATH + 64];
    HMODULE module = nullptr;
    static wchar_t path[MAX_PATH];

    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCWSTR>(address), &module)
        && GetModuleFileNameW(module, path, MAX_PATH) > 0) {
        // Keep only the file name, because the folder can hold the user's name.
        const wchar_t *base = wcsrchr(path, L'\\');
        _snprintf_s(line, sizeof(line), _TRUNCATE, "%ls+0x%llx", base ? base + 1 : path,
                    static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(module)));
    } else {
        _snprintf_s(line, sizeof(line), _TRUNCATE, "0x%llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(address)));
    }

    put(f, line);
}

/// Writes the stack that crashed, one frame per line.
void putStack(HANDLE f, EXCEPTION_POINTERS *ep)
{
#if defined(_M_X64) || defined(_M_ARM64)
    // A backtrace from the filter stops at the exception dispatcher on ARM64, so unwind from the crash's own registers.
    static CONTEXT context;

    if (ep != nullptr) {
        context = *ep->ContextRecord;
    } else {
        RtlCaptureContext(&context);
    }

    for (int i = 0; i < 64; i++) {
#if defined(_M_X64)
        DWORD64 &pc = context.Rip;
        DWORD64 &sp = context.Rsp;
#else
        DWORD64 &pc = context.Pc;
        DWORD64 &sp = context.Sp;
#endif

        if (pc == 0) {
            break;
        }

        putAddress(f, reinterpret_cast<const void *>(pc));
        put(f, "\n");
        const DWORD64 oldPc = pc;
        const DWORD64 oldSp = sp;
        DWORD64 imageBase = 0;
        PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(pc, &imageBase, nullptr);

        if (function != nullptr) {
            void *handlerData = nullptr;
            DWORD64 establisherFrame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, pc, function, &context, &handlerData, &establisherFrame,
                             nullptr);
        } else {
            // A leaf function keeps its return address on the stack top (x64) or in the link register (ARM64).
#if defined(_M_X64)
            pc = *reinterpret_cast<const DWORD64 *>(sp);
            sp += 8;
#else
            pc = context.Lr;
#endif
        }

        if (pc == oldPc && sp == oldSp) {
            break;
        }
    }
#else
    static void *frames[64];
    const USHORT n = CaptureStackBackTrace(0, 64, frames, nullptr);

    for (USHORT i = 0; i < n; i++) {
        putAddress(f, frames[i]);
        put(f, "\n");
    }
#endif
}

/// Writes the .txt report and the .dmp minidump. @p ep is nullptr for an abort().
void writeReport(EXCEPTION_POINTERS *ep)
{
    // A later crash waits 5 s for the first report, then writes none.
    if (reportClaimed.exchange(true)) {
        Sleep(5000);
        return;
    }

    SYSTEMTIME t;
    GetSystemTime(&t);
    static wchar_t base[MAX_PATH + 64];
    _snwprintf_s(base, _countof(base), _TRUNCATE, L"%ls\\crash-%04u%02u%02u-%02u%02u%02u-%lu", dirPath, unsigned(t.wYear),
                 unsigned(t.wMonth), unsigned(t.wDay), unsigned(t.wHour), unsigned(t.wMinute), unsigned(t.wSecond),
                 GetCurrentProcessId());
    static wchar_t name[MAX_PATH + 72];
    _snwprintf_s(name, _countof(name), _TRUNCATE, L"%ls.txt", base);
    HANDLE f = CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (f == INVALID_HANDLE_VALUE) {
        return;
    }

    static char line[256];
    put(f, header);

    if (ep != nullptr) {
        _snprintf_s(line, sizeof(line), _TRUNCATE, "Exception: 0x%08lx at ", ep->ExceptionRecord->ExceptionCode);
        put(f, line);
        putAddress(f, ep->ExceptionRecord->ExceptionAddress);
        put(f, "\n");
    } else {
        put(f, "Signal: SIGABRT\n");
    }

    put(f, "Thread: ");
    put(f, threadName != nullptr ? threadName : "other");
    put(f, "\n");

    if (crashreport::assertion[0] != '\0') {
        put(f, "Engine assertion: ");
        put(f, crashreport::assertion);
        put(f, "\n");
    }

    put(f, "Stack:\n");
    putStack(f, ep);

    CloseHandle(f);
    _snwprintf_s(name, _countof(name), _TRUNCATE, L"%ls.dmp", base);
    HANDLE dump = CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);

    // A crashed thread cannot dump itself reliably, so the dump thread does it, within 10 s.
    if (dump != INVALID_HANDLE_VALUE && dumpRequested != nullptr) {
        dumpFile = dump;
        dumpException = {GetCurrentThreadId(), ep, FALSE};
        dumpHasException = ep != nullptr;
        SetEvent(dumpRequested);
        const HANDLE ends[] = {dumpDone, dumpThreadHandle};

        // The dump thread is gone when the process is exiting. After a timeout it may still write, so keep the file open.
        if (WaitForMultipleObjects(2, ends, FALSE, 10000) != WAIT_TIMEOUT) {
            CloseHandle(dump);
        }
    }
}

// After a stack overflow the handler runs on what is left of the stack, so keep enough for it.
void reserveOverflowStack()
{
    ULONG size = 64 * 1024;
    SetThreadStackGuarantee(&size);
}

LONG WINAPI onException(EXCEPTION_POINTERS *ep)
{
    writeReport(ep);
    return previousFilter != nullptr ? previousFilter(ep) : EXCEPTION_CONTINUE_SEARCH;
}

void onAbort(int)
{
    writeReport(nullptr);
}
}

namespace crashreport
{
bool installPlatform(const QString &dir, const QByteArray &text)
{
    const QString native = QDir::toNativeSeparators(dir);

    if (native.size() >= MAX_PATH) {
        return false;
    }

    native.toWCharArray(dirPath);
    dirPath[native.size()] = L'\0';
    strncpy_s(header, sizeof(header), text.constData(), _TRUNCATE);
    dumpRequested = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    dumpDone = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    dumpThreadHandle = dumpRequested != nullptr && dumpDone != nullptr
                       ? CreateThread(nullptr, 64 * 1024, dumpThread, nullptr, 0, nullptr)
                       : nullptr;

    if (dumpThreadHandle == nullptr) {
        dumpRequested = nullptr;
    }

    reserveOverflowStack();
    const LPTOP_LEVEL_EXCEPTION_FILTER previous = SetUnhandledExceptionFilter(onException);

    if (previous != onException) {
        previousFilter = previous;
    }

    signal(SIGABRT, onAbort);
    return true;
}

void setThreadName(const char *name)
{
    threadName = name;
}

void *threadEnter()
{
    reserveOverflowStack();
    return nullptr;
}

void threadLeave(void *)
{
}
}
