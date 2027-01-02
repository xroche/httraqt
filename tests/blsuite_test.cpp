// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Runs httrack's browser-login conformance suite (tests/browserlogin/blsuite.c) against the Qt WebEngine backend, if the
// build has it, or with --backend against the WebView2 library WhttBrowserLogin.dll.
// Usage: blsuite_test BLSERVER_DIR PYTHON [--absent-leg] [--backend LIB]. The scratch folder is HTTRAQT_TEST_DIR,
// from run_home.cmake.

#include <QApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QEventLoop>
#include <QLibrary>
#include <QScreen>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef Q_OS_WIN
#include <shlobj.h>
#else
#include <csignal>
#endif
#include "blserver_helpers.h"
#include "blsuite.h"
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
#include "qtbrowserlogin.h"
#endif

namespace
{

struct Report {
    int fails = 0;
    int summaries = 0;
    bool passed = false;
};

/// Points the variables the suite scans into SCRATCH and moves there, before Qt reads any of them.
bool enterScratch(const QString &scratch)
{
    const struct {
        const char *var;
        const char *dir;
    } dirs[] = {
        {"HOME", "home"}, {"TMPDIR", "tmp"}, {"XDG_CONFIG_HOME", "config"}, {"XDG_DATA_HOME", "data"},
        {"XDG_CACHE_HOME", "cache"}, {"XDG_STATE_HOME", "state"}, {"XDG_RUNTIME_DIR", "run"},
#ifdef Q_OS_WIN
        // The shell builds its known folders from USERPROFILE, so they keep their usual place under it.
        {"USERPROFILE", "home"}, {"LOCALAPPDATA", "home/AppData/Local"}, {"APPDATA", "home/AppData/Roaming"},
        {"TMP", "tmp"}, {"TEMP", "tmp"},
#endif
    };

    for (const auto &d : dirs) {
        const QString path = scratch + "/" + d.dir;

        if (!QDir().mkpath(path)) {
            return false;
        }

        qputenv(d.var, QFile::encodeName(QDir::toNativeSeparators(path)));
    }

    // Chromium refuses a runtime folder others can read.
    QFile::setPermissions(scratch + "/run", QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    return QDir::setCurrent(scratch);
}

/// The host loop blsuite_run() asks for: it turns the event loop in 2 ms steps until DONE holds or TIMEOUT_MS pass.
int hostLoop(void *, blsuite_pred_fn done, void *arg, uint32_t timeoutMs)
{
    QDeadlineTimer deadline(timeoutMs);
    int r;

    while (!(r = done(arg)) && !deadline.hasExpired()) {
        QEventLoop step;
        QTimer::singleShot(2, &step, &QEventLoop::quit);
        step.exec();
    }

    return r;
}

void reportLine(void *ctx, blsuite_verdict verdict, const char *caseName, const char *text, int line)
{
    static const char *const names[] = {"FAIL", "SKIP", "NOTE", "PASS"};
    Report *r = static_cast<Report *>(ctx);

    if (line == 0 && std::strcmp(caseName, "summary") == 0) {
        r->summaries++;
        r->passed = verdict == BLSUITE_PASS;
    } else if (verdict == BLSUITE_FAIL) {
        r->fails++;
    }

    if (line > 0) {
        std::printf("%s %s: %s [blsuite.c:%d]\n", names[verdict], caseName, text, line);
    } else {
        std::printf("%s %s: %s\n", names[verdict], caseName, text);
    }

    std::fflush(stdout);
}

/// Kills blserver.py, then exits with CODE at once, so a WebEngine teardown crash cannot change the verdict.
[[noreturn]] void quitNow(QProcess &server, qint64 serverPid, int code)
{
    server.kill();
    server.waitForFinished(5000);

    if (serverPid > 0) {
#ifdef Q_OS_WIN
        if (HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(serverPid))) {
            TerminateProcess(h, 1);
            CloseHandle(h);
        }
#else
        ::kill(static_cast<pid_t>(serverPid), SIGKILL);
#endif
    }

    std::fflush(stdout);
    std::fflush(stderr);
#ifdef Q_OS_WIN
    // _Exit unloads DLLs, where the WebView2 backend's static COM objects can deadlock (#535).
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));
#endif
    std::_Exit(code);
}

} // namespace

int main(int argc, char **argv)
{
    const QByteArray scratchEnv = qgetenv("HTTRAQT_TEST_DIR");

    bool absentLeg = false;
    QString backend;
    bool usage = argc < 3 || scratchEnv.isEmpty();

    for (int i = 3; !usage && i < argc; i++) {
        if (std::strcmp(argv[i], "--absent-leg") == 0) {
            absentLeg = true;
        } else if (std::strcmp(argv[i], "--backend") == 0 && i + 1 < argc) {
            backend = QFile::decodeName(argv[++i]);
        } else {
            usage = true;
        }
    }

    if (usage) {
        std::printf("usage: HTTRAQT_TEST_DIR=SCRATCH blsuite_test BLSERVER_DIR PYTHON [--absent-leg] [--backend LIB]\n");
        return 2;
    }

    const QString scratch = QDir(QFile::decodeName(scratchEnv)).absolutePath();
    const QString blserverDir = QFile::decodeName(argv[1]);
    const QString python = QFile::decodeName(argv[2]);

    if (python.isEmpty() || !QFile::exists(python) || !QFile::exists(blserverDir + "/blserver.py")) {
        std::printf("FAIL: blsuite needs Python 3 and httrack's tests/browserlogin, got [%s] [%s]\n", qPrintable(python),
                    qPrintable(blserverDir));
        return 1;
    }

    if (!enterScratch(scratch)) {
        std::printf("FAIL: cannot set up the scratch folder %s\n", qPrintable(scratch));
        return 1;
    }

    QApplication app(argc, argv);
    const QRect avail = app.primaryScreen()->availableGeometry();
    std::printf("blsuite: screen area %dx%d\n", avail.width(), avail.height()); // the suite's window must fit in it
    QProcess server;
    const QString readyFile = scratch + "/ready.json";
    // The browser-gone case kills every child of this process, so blserver.py must not be one.
    const QJsonObject ready = startBlserver(server, python, blserverDir, readyFile, /*detach=*/true);
    server.waitForFinished(5000);
    const qint64 serverPid = server.readAllStandardOutput().trimmed().toLongLong();

    if (ready.isEmpty()) {
        std::printf("FAIL: blserver.py did not start\n");
        quitNow(server, serverPid, 1);
    }

    trustBlserverCert(ready);
    const QByteArray readyPath = QFile::encodeName(readyFile);
    const QByteArray scratchPath = QFile::encodeName(QDir::toNativeSeparators(scratch)); // as the variables enterScratch() sets
    Report report;
    blsuite_options o;
    std::memset(&o, 0, sizeof(o));
    o.engine = backend.isEmpty() ? "qt" : "webview2";
    o.ready_file = readyPath.constData();
    o.scratch = scratchPath.constData();
    o.absent_leg = absentLeg ? 1 : 0;
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
    o.get = qtBrowserLoginTable;
    o.get_test = qtBrowserLoginTestTable;
#else
    if (backend.isEmpty()) {
        std::printf("FAIL: this build has no Qt WebEngine, so the suite needs --backend\n");
        quitNow(server, serverPid, 1);
    }
#endif
    o.report = reportLine;
    o.report_ctx = &report;

    if (!backend.isEmpty()) {
#ifdef Q_OS_WIN
        // WhttBrowserLogin.dll keeps its profiles there, so the suite's disk scan must see that folder.
        wchar_t local[MAX_PATH];
        const bool found = SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, local));
        const QString shell = found ? QDir::fromNativeSeparators(QString::fromWCharArray(local)) : QString();

        if (!shell.startsWith(scratch + "/", Qt::CaseInsensitive)) {
            std::printf("FAIL: the shell's LocalAppData folder [%s] is outside %s\n", qPrintable(shell),
                        qPrintable(scratch));
            quitNow(server, serverPid, 1);
        }
#endif
        // Loaded after enterScratch(), as blsuite.h requires, and never unloaded.
        QLibrary lib(backend);
        o.get = reinterpret_cast<hts_browser_login_get_fn>(lib.resolve(HTS_BROWSER_LOGIN_ENTRY));
        o.get_test = reinterpret_cast<hts_browser_login_get_test_fn>(lib.resolve(HTS_BROWSER_LOGIN_TEST_ENTRY));

        if (o.get == nullptr || o.get_test == nullptr) {
            std::printf("FAIL: %s: %s\n", qPrintable(backend), qPrintable(lib.errorString()));
            quitNow(server, serverPid, 1);
        }
    }

    const hts_browser_login_api *api = o.get(HTS_BROWSER_LOGIN_ABI);
    const hts_browser_login_test_api *tapi = o.get_test(HTS_BROWSER_LOGIN_ABI);

    if (api == nullptr || tapi == nullptr) {
        std::printf("FAIL: the backend serves no ABI %d table\n", HTS_BROWSER_LOGIN_ABI);
        quitNow(server, serverPid, 1);
    }

    const int r = blsuite_run(api, tapi, hostLoop, nullptr, &o);

    if (r < 0) {
        std::printf("FAIL: blsuite_run() refused its arguments or the ready file\n");
        quitNow(server, serverPid, 1);
    }

    // The verdict is the summary line's, and it must agree with the FAIL lines and the return value.
    const bool consistent = report.summaries == 1 && report.fails == r && report.passed == (r == 0);

    if (!consistent) {
        std::printf("FAIL: %d FAIL line(s) and %d summary line(s) for %d failure(s)\n", report.fails, report.summaries, r);
    }

    quitNow(server, serverPid, consistent && report.passed ? 0 : 1);
}
