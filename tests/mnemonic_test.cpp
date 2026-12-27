// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche
#include <cstdio>
#include "mnemonic.h"

static int failures = 0;

static void expect(const QStringList &got, const QStringList &want, const char *what)
{
    if (got != want) {
        std::printf("FAIL: %s: got [%s]\n", what, qPrintable(got.join("][")));
        failures++;
    }
}

int main()
{
    expect(withMnemonics({{"File", 'F'}, {"Preferences", 'P'}, {"Mirror", 'M'}, {"Log", 'L'}, {"Window", 'W'}, {"Help", 'H'}}),
    {"&File", "&Preferences", "&Mirror", "&Log", "&Window", "&Help"}, "the English menu bar uses WinHTTrack's letters");
    expect(withMnemonics({{"New project", 'N'}, {"Exit", 'x'}}), {"&New project", "E&xit"}, "a preferred letter inside the text");
    expect(withMnemonics({{"Fichier", 'F'}, {"Préférences", 'P'}, {"Miroir", 'M'}, {"Journal", 'L'}, {"Fenêtre", 'W'}, {"Aide", 'H'}}),
    {"&Fichier", "&Préférences", "&Miroir", "Journa&l", "F&enêtre", "&Aide"}, "a text takes its letter anywhere, else its first free one");
    expect(withMnemonics({{"Save", 'S'}, {"Search", 'S'}}), {"&Save", "S&earch"}, "two texts never share a letter");
    expect(withMnemonics({{"Load", QChar()}, {"Log", 'L'}}), {"Load", "&Log"}, "a null letter leaves the text alone and takes nothing");
    expect(withMnemonics({{"&Ouvrir...", 'O'}, {"Options", 'O'}}), {"&Ouvrir...", "O&ptions"}, "a catalog's own letter stays and is taken");
    expect(withMnemonics({{"Ouvrir", 'N'}, {"&Options", 'O'}}), {"O&uvrir", "&Options"}, "a catalog's letter is taken before earlier texts choose");
    expect(withMnemonics({{"R&&D", 'D'}}), {"R&&&D"}, "a literal && is not an Alt letter");
    expect(withMnemonics({{"123", '1'}}), {"123"}, "a text without letters gets no Alt letter");
    std::printf("mnemonic: %s\n", failures ? "FAIL" : "all checks passed");
    return failures != 0;
}
