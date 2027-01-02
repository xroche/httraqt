// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

// The handler runs in a damaged process, so it avoids allocation and locks, except in the Symbols section.
// An alarm kills the process if a loader lock hangs it.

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
#ifdef __linux__
#include <ucontext.h>
#endif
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
pthread_key_t nameKey;
bool nameKeyMade = false;
// The first crashing thread claims the report for good.
std::atomic<bool> reportClaimed{false};
std::atomic<pthread_t> reportingThread{};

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

/// Writes @p v in @p base.
void putNumber(int fd, uint64_t v, unsigned base = 10)
{
    char buf[24];
    int i = sizeof(buf) - 1;
    buf[i] = '\0';

    do {
        buf[--i] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v != 0 && i > 0);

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

/// Was the signal sent by a process rather than raised by a fault? macOS gives a sent SIGSEGV a fault's code, so it cannot tell.
bool wasSent(const siginfo_t *info)
{
    return info->si_code <= 0 || info->si_code == SI_USER || info->si_code == SI_QUEUE;
}

// Returns where the signal interrupted the thread, or 0 where this is not known.
uintptr_t interruptedAt(const void *context)
{
#if defined(__linux__) && defined(__x86_64__)
    return uintptr_t(static_cast<const ucontext_t *>(context)->uc_mcontext.gregs[REG_RIP]);
#elif defined(__linux__) && defined(__aarch64__)
    return uintptr_t(static_cast<const ucontext_t *>(context)->uc_mcontext.pc);
#else
    (void) context;
    return 0;
#endif
}

void writeReport(int sig, const siginfo_t *info, const void *context)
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
    if (!wasSent(info)) {
        put(fd, ", address 0x");
        putNumber(fd, uintptr_t(info->si_addr), 16);
    }

    put(fd, "\nThread: ");
    const char *thread = nameKeyMade ? static_cast<const char *>(pthread_getspecific(nameKey)) : nullptr;
    put(fd, thread != nullptr ? thread : "other");
    put(fd, "\n");

    if (crashreport::assertion[0] != '\0') {
        put(fd, "Engine assertion: ");
        put(fd, crashreport::assertion);
        put(fd, "\n");
    }

    put(fd, "Stack:\n");
    void *frames[64];
    const int all = backtrace(frames, 64);
    // The frames above the interrupted one are the handler's own, and glibc leaves its trampoline unnamed.
    int first = 0;

    while (first < all && uintptr_t(frames[first]) != interruptedAt(context)) {
        first++;
    }

    first = first < all ? first : 0;
    const int n = all - first;

    for (int i = first; i < all; i++) {
        put(fd, "0x");
        putNumber(fd, uintptr_t(frames[i]), 16);
        put(fd, "\n");
    }

    // Modules come after the stack, because macOS takes a dyld lock to list them.
    putModules(fd);

    // Names come last, because finding them takes the loader lock, which a crashed thread may hold.
    put(fd, "Symbols:\n");

    while (crashreport::hangForTest) {
        pause();
    }

    backtrace_symbols_fd(frames + first, n, fd);
    close(fd);
}

void onSignal(int sig, siginfo_t *info, void *context)
{
    const int saved = errno;
    // The launcher may have blocked SIGALRM, which would defeat the alarm.
    struct sigaction alarmDefault = {};
    alarmDefault.sa_handler = SIG_DFL;
    sigaction(SIGALRM, &alarmDefault, nullptr);
    sigset_t alarmOnly;
    sigemptyset(&alarmOnly);
    sigaddset(&alarmOnly, SIGALRM);
    pthread_sigmask(SIG_UNBLOCK, &alarmOnly, nullptr);
    alarm(10);
    const pthread_t self = pthread_self();

    // A fault inside the handler skips the report. Another thread waits 5 s for the first report, then writes none.
    if (!reportClaimed.exchange(true)) {
        reportingThread = self;
        writeReport(sig, info, context);
    } else if (!pthread_equal(reportingThread.load(), self)) {
        const timespec wait = {5, 0};
        nanosleep(&wait, nullptr);
    }

    // The previous handler may recover or take its time, so the alarm stops here.
    alarm(0);

    // Give the signal back to the system, a sanitizer or Apple's crash reporter.
    sigaction(sig, &previous[sig], nullptr);

    // A fault happens again on return, but a sent signal does not, and macOS cannot tell them apart.
#ifdef __APPLE__
    raise(sig);
#else
    if (wasSent(info) || sig == SIGABRT) {
        raise(sig);
    }
#endif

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

    nameKeyMade = pthread_key_create(&nameKey, nullptr) == 0;

    for (int sig : fatalSignals) {
        // A signal the launcher told us to ignore stays ignored.
        if (sigaction(sig, nullptr, &previous[sig]) != 0 || previous[sig].sa_handler == SIG_IGN) {
            continue;
        }

        struct sigaction sa = {};
        sa.sa_sigaction = onSignal;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
        sigemptyset(&sa.sa_mask);
        sigaction(sig, &sa, nullptr);
    }

    return true;
}

void setThreadName(const char *name)
{
    if (nameKeyMade) {
        pthread_setspecific(nameKey, name);
    }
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

    stack_t current = {};

    // Leave alone a stack someone else installed since.
    if (sigaltstack(nullptr, &current) == 0 && current.ss_sp == stack) {
        stack_t off = {};
        off.ss_flags = SS_DISABLE;
        sigaltstack(&off, nullptr);
    }

    delete[] static_cast<char *>(stack);
}
}
