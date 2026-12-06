// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "cmdquote.h"

int main()
{
#ifndef HTTRACK_VERSION_NUMBER
    return 77; // httrack 3.52.0 has no hts_split_command
#else
    struct {
        const char *value;
        const char *expected;
    } cases[] = {
        {"plain", "plain"},
        {"two  spaces", "two  spaces"},
        {"<a href=\"x\">", "<a href=\"x\">"},
        {"C:\\dir\\", "C:\\dir\\"},
        {"a\\\\b", "a\\\\b"},
        {"", ""},
        {"tab\there\r\nend", "tab here  end"},
        {"caf\xc3\xa9", "caf\xc3\xa9"},
    };
    int failures = 0;

    for (const auto &c : cases) {
        const QString cmd = "-x " + quoteCommandArg(QString::fromUtf8(c.value)) + " -y";
        int argc = 0;
        char **argv = hts_split_command("t", cmd.toUtf8().constData(), &argc);

        if (argv == nullptr || argc != 4 || QString::fromUtf8(argv[2]) != QString::fromUtf8(c.expected)
                || QString::fromUtf8(argv[3]) != "-y") {
            std::printf("FAIL: [%s] from command [%s]\n", c.value, cmd.toUtf8().constData());
            failures++;
        }

        hts_free(argv);
    }

    return failures != 0;
#endif
}
