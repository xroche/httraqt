// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef HTTRAQT_TESTS_MENUITEMS_H
#define HTTRAQT_TESTS_MENUITEMS_H

#include <QString>
#include "httraqt.h"

/// Are all Preferences items but the end notice enabled? Returns 1 if all are, 0 if none is, and -1 for a mix.
inline int preferencesItemsOn(const HTTraQt *app)
{
    int on = 0, count = 0;

    for (const QAction *a : app->menuPreferences->actions()) {
        if (!a->isSeparator() && a != app->endNoticeAct) {
            count++;
            on += a->isEnabled();
        }
    }

    return on == count ? 1 : on == 0 ? 0 : -1;
}

/// Which menu items does wizard page @p page set wrong? Returns their names, or "" when all are right.
inline QString wrongMenuItems(const HTTraQt *app, int page)
{
    static const char *const names[] = {"Browse", "View log", "View error log", "Pause", "View transfers",
                                        "Modify options", "Preferences items", "End notice",
                                        "macOS Preferences item"
                                       };
    // WinHTTrack enables the mirror items only while one runs, and greys Preferences during and after it. The end notice stays.
    static const bool expected[6][9] = {
        {true, false, false, false, false, false, true, true, true},     // start
        {true, false, false, false, false, false, true, true, true},     // project
        {true, false, false, false, false, false, true, true, true},     // options
        {true, false, false, false, false, false, true, true, true},     // confirm
        {true, true, true, true, true, true, false, true, false},        // progress
        {true, false, false, false, false, false, false, true, false},   // end
    };
    const int prefs = preferencesItemsOn(app);
    const bool got[] = {app->browseAct->isEnabled(), app->viewLogAct->isEnabled(), app->viewErrLogAct->isEnabled(),
                        app->pauseOptAct->isEnabled(), app->viewTransferAct->isEnabled(), app->modifyOptAct->isEnabled(),
                        prefs == 1, app->endNoticeAct->isEnabled(), app->macPrefsAct->isEnabled()
                       };
    QString wrong;

    for (int i = 0; i < 9; i++) {
        if (got[i] != expected[page][i] || (i == 6 && prefs < 0)) {
            wrong += QString(" ") + names[i];
        }
    }

    return wrong;
}

#endif
