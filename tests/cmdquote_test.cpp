// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "cmdquote.h"

int main()
{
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
        {"\xef\xbb\xbf-x", "\xef\xbb\xbf-x"}, // a leading U+FEFF stays
        {"   ", "   "},
        {"\"", "\""},
        {"\xf0\x9f\x98\x80", "\xf0\x9f\x98\x80"}, // U+1F600, outside the BMP
    };
    int failures = 0;

    for (const auto &c : cases) {
        const QString cmd = "-x " + quoteCommandArg(exactUtf8(c.value)) + " -y";
        int argc = 0;
        char **argv = hts_split_command("t", cmd.toUtf8().constData(), &argc);

        if (argv == nullptr || argc != 4 || QByteArray(argv[2]) != QByteArray(c.expected)
                || QString::fromUtf8(argv[3]) != "-y") {
            std::printf("FAIL: [%s] from command [%s]\n", c.value, cmd.toUtf8().constData());
            failures++;
        }

        hts_free(argv);
    }

    // commandArgv() gives hts_main2() what the quoted, joined and split command line gave.
    QStringList args;
    QStringList quoted;

    for (const auto &c : cases) {
        args << exactUtf8(c.value);
        quoted << quoteCommandArg(exactUtf8(c.value));
    }

    int argc = 0;
    char **argv = hts_split_command("t", quoted.join(' ').toUtf8().constData(), &argc);
    QByteArrayList split;

    for (int i = 0; argv != nullptr && i < argc; i++) {
        split << argv[i];
    }

    hts_free(argv);

    if (commandArgv("t", args) != split || split.size() != args.size() + 1) {
        std::printf("FAIL: commandArgv() differs from the split command line\n");
        failures++;
    }

    return failures != 0;
}
