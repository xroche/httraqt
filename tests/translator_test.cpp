// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "httraqt.h"

HTTraQt *mainWidget = nullptr;

int MessageBox::exec(void *, const QString &, const QString &, int)
{
    return 0;
}

int main()
{
    const int count = _BROWS_NAME + 2; // engText ends with an empty entry
    int failures = 0;

    if (cTranslator::translate(_PROG_NAME) != "HTTraQt" || cTranslator::translate(_BROWS_NAME) != "Browser name") {
        std::printf("FAIL: the first or last entry is wrong\n");
        failures++;
    }

    // Past the end of the table: the old bound accepted ids up to 3 times the size.
    for (int id : {count, count + 1, 2 * count, 3 * count - 1, -1}) {
        if (!cTranslator::translate(id).isEmpty()) {
            std::printf("FAIL: translate(%d) of %d is not empty\n", id, count);
            failures++;
        }
    }

    return failures != 0;
}
