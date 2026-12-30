// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HTTRAQT_TESTS_MENUITEMS_H
#define HTTRAQT_TESTS_MENUITEMS_H

#include <QString>
#include "httraqt.h"

/// Is every Preferences item but the end notice set to @p enabled?
inline bool preferencesItemsAre(const HTTraQt *app, bool enabled)
{
    for (const QAction *a : app->menuPreferences->actions()) {
        if (!a->isSeparator() && a != app->endNoticeAct && a->isEnabled() != enabled) {
            return false;
        }
    }

    return true;
}

/// Which menu items does wizard page @p page set wrong? Returns their names, or "" when all are right.
inline QString wrongMenuItems(const HTTraQt *app, int page)
{
    static const char *const names[] = {"Browse", "View log", "View error log", "Pause", "View transfers",
                                        "Modify options", "Preferences menu", "End notice", "macOS Preferences item"
                                       };
    // WinHTTrack enables the mirror items only while one runs, and greys Preferences during and after it. The end notice stays.
    static const bool expected[6][9] = {
        {true, false, false, false, false, false, true, true, true},    // start
        {true, false, false, false, false, false, true, true, true},    // project
        {true, false, false, false, false, false, true, true, true},    // options
        {true, false, false, false, false, false, true, true, true},    // confirm
        {true, true, true, true, true, true, true, true, false},        // progress
        {true, false, false, false, false, false, true, true, false},   // end
    };
    const bool got[] = {app->browseAct->isEnabled(), app->viewLogAct->isEnabled(), app->viewErrLogAct->isEnabled(),
                        app->pauseOptAct->isEnabled(), app->viewTransferAct->isEnabled(), app->modifyOptAct->isEnabled(),
                        app->menuPreferences->isEnabled(), app->endNoticeAct->isEnabled(), app->macPrefsAct->isEnabled()
                       };
    QString wrong;

    for (int i = 0; i < 9; i++) {
        if (got[i] != expected[page][i]) {
            wrong += QString(" ") + names[i];
        }
    }

    if (!preferencesItemsAre(app, page < 4)) {
        wrong += " Preferences items";
    }

    return wrong;
}

#endif
