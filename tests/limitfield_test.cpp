// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include "limitfield.h"

static int failures = 0;

static void expectSame(const char *what, double bytes, double mb, const QString &text)
{
    const double back = readLimit(text);

    if (back != mb) {
        std::printf("FAIL: %s %.17g bytes: shown as \"%s\", read back as %.17g MB, expected %.17g\n",
                    what, bytes, qPrintable(text), back, mb);
        failures++;
    }
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    // Each limit, shown and then read back with no edit, must give the same MB value.
    for (double bytes : {100000.0, 50.0, 0.0, 3e8, 9007199254740991.0, -1.0}) {
        const double mb = bytes < 0 ? -1.0 : bytes / 1048576.0;

        QComboBox box;
        box.setEditable(true);
        // The MaxRate items, as in optionslimits.cpp.
        box.insertItems(0, {"", "0.0001", "0.001", "0.01", "0.1", "0.5", "1", "5", "20", "50", "75", "100", "250"});
        setLimit(box, mb);
        expectSame("combo", bytes, mb, box.currentText());

        QLineEdit edit;
        setLimit(edit, mb);
        expectSame("line edit", bytes, mb, edit.text());
    }

    return failures != 0;
}
