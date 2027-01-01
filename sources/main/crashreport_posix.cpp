// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

// The handler runs in a damaged process, so it calls only async-signal-safe functions, and backtrace().

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <execinfo.h>
#include <new>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#include <QFile>
#include "includes/crashreport_platform.h"

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace
{
const int fatalSignals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
const size_t stackSize = 64 * 1024;

int dirFd = -1;
char header[1024];
struct sigaction previous[NSIG];
std::atomic<bool> busy{false};
thread_local bool inHandler = false;

void put(int fd, const char *s)
{
    size_t n = strlen(s);

    while (n > 0) {
        const ssize_t w = write(fd, s, n);

        if (w <= 0) {
            return;
        }

        s += w;
        n -= size_t(w);
    }
}

/// Writes @p v in @p base, with at least @p width digits.
void putNumber(int fd, uint64_t v, unsigned base = 10, int width = 1)
{
    char buf[24];
    int i = sizeof(buf) - 1;
    buf[i] = '\0';

    do {
        buf[--i] = "0123456789abcdef"[v % base];
        v /= base;
    } while ((v != 0 || sizeof(buf) - 1 - i < size_t(width)) && i > 0);

    put(fd, buf + i);
}

const char *signalName(int sig)
{
    switch (sig) {
        case SIGSEGV:
            return "SIGSEGV";

        case SIGBUS:
            return "SIGBUS";

        case SIGILL:
            return "SIGILL";

        case SIGFPE:
            return "SIGFPE";

        case SIGABRT:
            return "SIGABRT";

        default:
            return "?";
    }
}

/// Fills @p name with "crash-YYYYMMDD-HHMMSS-PID.txt", in UTC, without gmtime(), which may lock.
void reportName(char *name, size_t size, int64_t now, long pid)
{
    const int64_t days = now / 86400;
    const int64_t secs = now % 86400;
    // Howard Hinnant's days_from_civil, reversed.
    const int64_t z = days + 719468;
    const int64_t era = z / 146097;
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    const int64_t d = doy - (153 * mp + 2) / 5 + 1;
    const int64_t m = mp < 10 ? mp + 3 : mp - 9;
    const int64_t y = yoe + era * 400 + (m <= 2);
    const int64_t fields[] = {y, m, d, secs / 3600, secs / 60 % 60, secs % 60};
    const int widths[] = {4, 2, 2, 2, 2, 2};
    size_t at = 0;
    auto add = [&](char c) {
        if (at + 1 < size) {
            name[at++] = c;
        }
    };
    auto addNumber = [&](int64_t v, int width) {
        char digits[20];
        int n = 0;

        do {
            digits[n++] = char('0' + v % 10);
            v /= 10;
        } while (v != 0 && n < 20);

        for (int k = n; k < width; k++) {
            add('0');
        }

        while (n > 0) {
            add(digits[--n]);
        }
    };

    for (const char *p = "crash-"; *p; p++) {
        add(*p);
    }

    for (int i = 0; i < 6; i++) {
        addNumber(fields[i], widths[i]);

        if (i == 2) {
            add('-');
        }
    }

    add('-');
    addNumber(pid, 1);

    for (const char *p = ".txt"; *p; p++) {
        add(*p);
    }

    name[at] = '\0';
}

/// Lists where the executable modules are loaded, so that addresses in the stack can be turned into lines.
void putModules(int fd)
{
    put(fd, "Modules:\n");
#ifdef __APPLE__

    for (uint32_t i = 0; i < _dyld_image_count(); i++) {
        const char *image = _dyld_get_image_name(i);

        // Apple's own libraries are named in the stack already.
        if (image == nullptr || strncmp(image, "/System/", 8) == 0 || strncmp(image, "/usr/lib/", 9) == 0) {
            continue;
        }

        put(fd, "0x");
        putNumber(fd, uintptr_t(_dyld_get_image_header(i)), 16);
        put(fd, " ");
        put(fd, image);
        put(fd, "\n");
    }

#else
    // The executable mappings of /proc/self/maps, copied line by line.
    const int maps = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);

    if (maps < 0) {
        return;
    }

    char line[512];
    size_t len = 0;
    bool skip = false;
    char c;

    while (read(maps, &c, 1) == 1) {
        if (c != '\n') {
            if (len + 1 < sizeof(line)) {
                line[len++] = c;
            } else {
                skip = true;
            }

            continue;
        }

        line[len] = '\0';

        if (!skip && strstr(line, " r-xp ") != nullptr) {
            put(fd, line);
            put(fd, "\n");
        }

        len = 0;
        skip = false;
    }

    close(maps);
#endif
}

void writeReport(int sig, const siginfo_t *info)
{
    char name[64];
    reportName(name, sizeof(name), int64_t(time(nullptr)), long(getpid()));
    const int fd = openat(dirFd, name, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);

    if (fd < 0) {
        return;
    }

    put(fd, header);
    put(fd, "Signal: ");
    putNumber(fd, uint64_t(sig));
    put(fd, " (");
    put(fd, signalName(sig));
    put(fd, "), code ");
    if (info->si_code < 0) {
        put(fd, "-");
    }

    putNumber(fd, uint64_t(info->si_code < 0 ? -int64_t(info->si_code) : int64_t(info->si_code)));
    // Only a fault has an address.
    if (info->si_code > 0) {
        put(fd, ", address 0x");
        putNumber(fd, uintptr_t(info->si_addr), 16);
    }

    put(fd, "\nThread: ");
    put(fd, crashreport::threadName != nullptr ? crashreport::threadName : "other");
    put(fd, "\n");

    if (crashreport::assertion[0] != '\0') {
        put(fd, "Engine assertion: ");
        put(fd, crashreport::assertion);
        put(fd, "\n");
    }

    put(fd, "Stack:\n");
    void *frames[64];
    const int n = backtrace(frames, 64);
    backtrace_symbols_fd(frames, n, fd);
    putModules(fd);
    close(fd);
}

void onSignal(int sig, siginfo_t *info, void *)
{
    const int saved = errno;

    if (!inHandler) {
        inHandler = true;

        // A second thread that crashes meanwhile waits, at most 5 s, so the first report gets written.
        for (int i = 0; busy.exchange(true) && i < 50; i++) {
            const timespec tenth = {0, 100 * 1000 * 1000};
            nanosleep(&tenth, nullptr);
        }

        writeReport(sig, info);
    }

    // Give the signal to whoever had it before: the system, a sanitizer, Apple's crash reporter.
    struct sigaction back = previous[sig];

    if (back.sa_handler == SIG_IGN) {
        back.sa_handler = SIG_DFL;
    }

    sigaction(sig, &back, nullptr);

    // A fault happens again on return. A signal that was sent does not, so send it again.
    if (info->si_code <= 0 || sig == SIGABRT) {
        raise(sig);
    }

    errno = saved;
}
}

namespace crashreport
{
bool installPlatform(const QString &dir, const QByteArray &text)
{
    dirFd = open(QFile::encodeName(dir).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);

    if (dirFd < 0) {
        return false;
    }

    strncpy(header, text.constData(), sizeof(header) - 1);
    // The first backtrace() loads libgcc and allocates, which the handler must not do.
    void *warm[2];
    backtrace(warm, 2);
    threadEnter();

    for (int sig : fatalSignals) {
        struct sigaction sa = {};
        sa.sa_sigaction = onSignal;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
        sigemptyset(&sa.sa_mask);
        sigaction(sig, &sa, &previous[sig]);
    }

    return true;
}

void *threadEnter()
{
    // Keep a stack that is there already, such as a sanitizer's.
    stack_t old = {};

    if (sigaltstack(nullptr, &old) == 0 && !(old.ss_flags & SS_DISABLE)) {
        return nullptr;
    }

    stack_t st = {};
    st.ss_sp = new (std::nothrow) char[stackSize];
    st.ss_size = stackSize;

    if (st.ss_sp == nullptr || sigaltstack(&st, nullptr) != 0) {
        delete[] static_cast<char *>(st.ss_sp);
        return nullptr;
    }

    return st.ss_sp;
}

void threadLeave(void *stack)
{
    if (stack == nullptr) {
        return;
    }

    stack_t off = {};
    off.ss_flags = SS_DISABLE;
    sigaltstack(&off, nullptr);
    delete[] static_cast<char *>(stack);
}
}
