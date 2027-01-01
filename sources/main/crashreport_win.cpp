// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

// The handler runs in a damaged process, so it prepares everything it can at install and does not allocate.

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
std::atomic<bool> busy{false};

void put(HANDLE f, const char *s)
{
    DWORD written = 0;
    WriteFile(f, s, DWORD(strlen(s)), &written, nullptr);
}

/// Writes "MODULE+0xOFFSET" for @p address, or the raw address.
void putAddress(HANDLE f, const void *address)
{
    char line[MAX_PATH + 64];
    HMODULE module = nullptr;
    wchar_t path[MAX_PATH];

    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCWSTR>(address), &module)
        && GetModuleFileNameW(module, path, MAX_PATH) > 0) {
        // The file name alone, because the folder can hold the user's name.
        const wchar_t *base = wcsrchr(path, L'\\');
        _snprintf_s(line, sizeof(line), _TRUNCATE, "%ls+0x%llx", base ? base + 1 : path,
                    static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(module)));
    } else {
        _snprintf_s(line, sizeof(line), _TRUNCATE, "0x%llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(address)));
    }

    put(f, line);
}

/// Writes the .txt report and the .dmp minidump. @p ep is nullptr for an abort().
void writeReport(EXCEPTION_POINTERS *ep)
{
    // A second thread that crashes meanwhile waits, at most 5 s, so the first report gets written.
    for (int i = 0; busy.exchange(true) && i < 50; i++) {
        Sleep(100);
    }

    SYSTEMTIME t;
    GetSystemTime(&t);
    wchar_t base[MAX_PATH + 64];
    _snwprintf_s(base, _countof(base), _TRUNCATE, L"%ls\\crash-%04u%02u%02u-%02u%02u%02u-%lu", dirPath, unsigned(t.wYear),
                 unsigned(t.wMonth), unsigned(t.wDay), unsigned(t.wHour), unsigned(t.wMinute), unsigned(t.wSecond),
                 GetCurrentProcessId());
    wchar_t name[MAX_PATH + 72];
    _snwprintf_s(name, _countof(name), _TRUNCATE, L"%ls.txt", base);
    HANDLE f = CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (f == INVALID_HANDLE_VALUE) {
        return;
    }

    char line[256];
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
    put(f, crashreport::threadName != nullptr ? crashreport::threadName : "other");
    put(f, "\n");

    if (crashreport::assertion[0] != '\0') {
        put(f, "Engine assertion: ");
        put(f, crashreport::assertion);
        put(f, "\n");
    }

    // The stack of this handler, which runs on top of the one that crashed.
    put(f, "Stack:\n");
    void *frames[64];
    const USHORT n = CaptureStackBackTrace(0, 64, frames, nullptr);

    for (USHORT i = 0; i < n; i++) {
        putAddress(f, frames[i]);
        put(f, "\n");
    }

    CloseHandle(f);
    _snwprintf_s(name, _countof(name), _TRUNCATE, L"%ls.dmp", base);
    HANDLE dump = CreateFileW(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (dump != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mei = {GetCurrentThreadId(), ep, FALSE};
        // MiniDumpNormal keeps the stacks, not the heap, so the file stays small.
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), dump, MiniDumpNormal, ep ? &mei : nullptr,
                          nullptr, nullptr);
        CloseHandle(dump);
    }
}

LONG WINAPI onException(EXCEPTION_POINTERS *ep)
{
    writeReport(ep);
    return EXCEPTION_CONTINUE_SEARCH;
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
    SetUnhandledExceptionFilter(onException);
    signal(SIGABRT, onAbort);
    return true;
}

// Windows runs the handler on the thread's own stack.
void *threadEnter()
{
    return nullptr;
}

void threadLeave(void *)
{
}
}
