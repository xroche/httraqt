// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// This is a loadable login backend for loginbackend_test. FAKE_BL_MODE "null" serves no table, "abi" a table
// of ABI 2, "pump" a cookies() that runs the event loop until FAKE_BL_PUMP is "stop", and "busy" that cookies()
// and a forget() that answers BUSY, and "noruntime" an available() that finds no runtime.
// Each call it gets is appended to the file FAKE_BL_LOG, and so are a window's end and the unload.
#include <QByteArray>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QMap>
#include <QTimer>
#include <cstdlib>
#include "htsbrowserlogin.h"

#ifdef _WIN32
#define FAKE_EXPORT extern "C" __declspec(dllexport)
#else
#define FAKE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

static void note(const QByteArray &line)
{
    QFile log(QString::fromLocal8Bit(qgetenv("FAKE_BL_LOG")));

    if (!log.fileName().isEmpty() && log.open(QIODevice::Append)) {
        log.write(line + "\n");
    }
}

namespace
{
struct Session {
    void *ctx;
    hts_browser_login_finished_fn finished;
    QByteArray profile;
};

QMap<hts_browser_login_id, Session> sessions;
hts_browser_login_id lastId = 0;

struct UnloadNote {
    ~UnloadNote()
    {
        note("unload");
    }
} unloadNote;
}

static int32_t HTS_BL_CALL fakeAvailable(char *version, size_t size)
{
    if (version != nullptr && size > 0) {
        version[0] = '\0';
    }

    return qgetenv("FAKE_BL_MODE") == "noruntime" ? 0 : 1;
}

static hts_browser_login_id HTS_BL_CALL fakeOpen(const hts_browser_login_request *r, int32_t *result)
{
    sessions.insert(++lastId, {r->ctx, r->on_finished, QByteArray(r->profile != nullptr ? r->profile : "")});
    note("open " + sessions[lastId].profile);

    if (result != nullptr) {
        *result = HTS_BL_RESULT_OK;
    }

    return lastId;
}

static void HTS_BL_CALL fakeClose(hts_browser_login_id id, int32_t mode)
{
    (void) mode;
    note("close");
    QTimer::singleShot(0, QCoreApplication::instance(), [id]() {
        if (sessions.contains(id)) {
            const Session s = sessions.take(id);
            s.finished(s.ctx, id, HTS_BL_RESULT_DISCARDED);
            note("end");
        }
    });
}

static int32_t HTS_BL_CALL fakeCookies(const char *profile, int32_t, hts_browser_login_cookie_fn, void *)
{
    note(QByteArray("cookies ") + profile);

    if (qgetenv("FAKE_BL_MODE") == "pump" || qgetenv("FAKE_BL_MODE") == "busy") {
        QElapsedTimer clock;
        clock.start();

        while (qgetenv("FAKE_BL_PUMP") != "stop" && clock.elapsed() < 10000) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        }

        note("cookies end");
    }

    return HTS_BL_RESULT_OK;
}

static int32_t HTS_BL_CALL fakeForget(const char *profile, int32_t, uint32_t)
{
    if (qgetenv("FAKE_BL_MODE") == "busy") {
        note(QByteArray("busy ") + profile);
        return HTS_BL_RESULT_BUSY;
    }

    for (const Session &s : sessions) {
        if (s.profile == profile) {
            note("forget with a window open");
        }
    }

    note(QByteArray("forget ") + profile);
    return HTS_BL_RESULT_OK;
}

// The no-entry build exports the same function under another name, so pick() finds no entry.
#ifdef FAKE_BL_NO_ENTRY
#define FAKE_ENTRY fake_browser_login_get
#else
#define FAKE_ENTRY hts_browser_login_get
#endif

FAKE_EXPORT const hts_browser_login_api *HTS_BL_CALL FAKE_ENTRY(uint32_t abi)
{
    static hts_browser_login_api table = {sizeof(hts_browser_login_api), HTS_BROWSER_LOGIN_ABI, fakeAvailable, fakeOpen,
                                          nullptr, fakeClose, fakeCookies, fakeForget
                                         };
    const QByteArray mode = qgetenv("FAKE_BL_MODE");
    note("get");

    if (mode == "null" || abi != HTS_BROWSER_LOGIN_ABI) {
        return nullptr;
    }

    table.abi = mode == "abi" ? HTS_BROWSER_LOGIN_ABI + 1 : HTS_BROWSER_LOGIN_ABI;
    return &table;
}
