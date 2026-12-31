// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QTBROWSERLOGIN_H
#define QTBROWSERLOGIN_H

#include <htsbrowserlogin.h>

/// Returns the Qt WebEngine backend's browser-login table for ABI, or null when it does not serve that ABI.
/// Call it first on the GUI thread, after the QApplication exists. The table lives until the process ends.
/// Known gap: a parent that is no Qt window stays unblocked.
/// Known issue: Qt never reports the cookies a KEEP profile stored in an earlier run. So cookies() answers UNSUPPORTED
/// for it, and a harvest misses them.
const hts_browser_login_api *qtBrowserLoginTable(uint32_t abi);

/// Chromium may still write a dropped profile's folder this long after, so the backend erases it again then.
const int qtBrowserLoginStaleDeleteMs = 1000;

#ifdef HTS_BROWSER_LOGIN_TEST
#include "htsbrowserlogin_test.h"

/// Returns the backend's test table for ABI, or null. Built only into the tests.
const hts_browser_login_test_api *qtBrowserLoginTestTable(uint32_t abi);

/// Test hook: makes the windows opened from now on block their parent with the event filters, as macOS does.
void qtBrowserLoginBlockByFilter(bool on);

/// Test hook: while ON, a harvest keeps waiting for late cookies and its session does not end.
void qtBrowserLoginHoldSettle(bool on);

class QString;

/// Test hook: a folder delete fails while HOOK returns false for it. Null removes the hook.
void qtBrowserLoginEraseHook(bool (*hook)(const QString &folder));
#endif

#endif
