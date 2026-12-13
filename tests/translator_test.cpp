// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QFile>
#include <QTemporaryDir>
#include "httraqt.h"

int MessageBox::exec(void *, const QString &, const QString &, int)
{
    return 0;
}

static int failures = 0;

// Ids outside the table must give an empty string.
static void expectOutOfRangeEmpty(const char *branch)
{
    const int count = _MIRROR_STOPPED + 2; // engText ends with an empty entry

    for (int id : {count, count + 1, 3 * count, -1}) {
        if (!cTranslator::translate(id).isEmpty()) {
            std::printf("FAIL: %s translate(%d) is not empty (table size %d)\n", branch, id, count);
            failures++;
        }
    }
}

int main()
{
    if (cTranslator::translate(_PROG_NAME) != "HTTraQt" || cTranslator::translate(_BROWS_NAME) != "Browser name") {
        std::printf("FAIL: translate(_PROG_NAME) or translate(_BROWS_NAME) is wrong\n");
        failures++;
    }

    expectOutOfRangeEmpty("untranslated:");

    QTemporaryDir dir;
    QFile catalog(dir.filePath("test.utf"));
    catalog.open(QIODevice::WriteOnly);
    catalog.write("LANGUAGE_NAME\nTest\nt000=Translated\n");
    catalog.close();
    cTranslator tr;

    if (!tr.loadTranslation(catalog.fileName()) || cTranslator::translate(_PROG_NAME) != "Translated") {
        std::printf("FAIL: the test catalog did not load\n");
        failures++;
    }

    expectOutOfRangeEmpty("translated:");

    return failures != 0;
}
