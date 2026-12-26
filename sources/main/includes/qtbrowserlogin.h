// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef QTBROWSERLOGIN_H
#define QTBROWSERLOGIN_H

#include <htsbrowserlogin.h>

/// Returns the Qt WebEngine backend's browser-login table for ABI, or null when it does not serve that ABI.
/// Call it first on the GUI thread, after the QApplication exists. The table lives until the process ends.
/// Known gap: a parent that is no Qt window gets the login window on top, but its input is not blocked.
/// Known issue: on Qt, cookies() cannot read cookies a disk profile stored in an earlier run.
const hts_browser_login_api *qtBrowserLoginTable(uint32_t abi);

#ifdef HTS_BROWSER_LOGIN_TEST
#include "htsbrowserlogin_test.h"

/// Returns the backend's test table for ABI, or null. Built only into the tests.
const hts_browser_login_test_api *qtBrowserLoginTestTable(uint32_t abi);

/// Sets the bound of harvests and cookies() reads to MS, or back to HTS_BL_HARVEST_MAX_MS when MS is negative.
void qtBrowserLoginSetHarvestBound(int ms);
#endif

#endif
