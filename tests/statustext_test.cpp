// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "check.h"
#include "statustext.h"
#include "translator.h"

static QString tr(int id)
{
    return cTranslator::translate(id);
}

int main()
{
    const QString shown = "shown before";

    // A stop wins over every other state.
    expect(statusText(true, false, false, false, 0, shown).isEmpty(), "stopping shows nothing");
    expect(statusText(true, true, true, true, 1, shown).isEmpty(), "stopping hides the pause and the parse");

    expect(statusText(false, true, true, false, 0, shown) == tr(_PAUSED), "paused, blink on: says paused");
    expect(statusText(false, true, false, false, 0, shown).isEmpty(), "paused, blink off: empty");
    expect(statusText(false, true, true, true, 3, shown) == tr(_PAUSED), "paused wins over the parse");

    expect(statusText(false, false, false, false, 0, shown) == tr(_RECFILES), "not parsing: receiving files");
    expect(statusText(false, false, true, false, 4, shown) == tr(_RECFILES), "not parsing ignores the phase and the blink");

    // hts_is_testing() phases, as httrack-library.h names them.
    expect(statusText(false, false, false, true, 0, shown) == tr(_PARSHTML), "phase 0: parsing HTML");
    expect(statusText(false, false, false, true, 1, shown) == tr(_TESTINGLINKS), "phase 1: testing links");
    expect(statusText(false, false, false, true, 2, shown) == tr(_PURG), "phase 2: purging");
    expect(statusText(false, false, false, true, 3, shown) == tr(_LCACHE), "phase 3: loading the cache");
    expect(statusText(false, false, false, true, 4, shown) == tr(_WAITTIME), "phase 4: waiting for the start time");
    expect(statusText(false, false, false, true, 5, shown) == tr(_TRDATA), "phase 5: transferring data");
    expect(statusText(false, false, false, true, 6, shown) == shown, "an unknown phase keeps the shown text");
    expect(statusText(false, false, false, true, -1, shown) == shown, "a negative phase keeps the shown text");

    // Each phase must say something different.
    const int ids[] = {_PAUSED, _RECFILES, _PARSHTML, _TESTINGLINKS, _PURG, _LCACHE, _WAITTIME, _TRDATA};
    for (int a : ids) {
        expect(!tr(a).isEmpty(), "every status text is non-empty");
        for (int b : ids) {
            expect(a == b || tr(a) != tr(b), "status texts are distinct");
        }
    }

    return exitCode();
}
