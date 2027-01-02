// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include "check.h"
#include "progresstext.h"
#include "translator.h"
#include "decimaldot.h"

static void expectText(const QString &got, const char *want)
{
    if (decimalDot(got) != QLatin1String(want)) {
        std::printf("FAIL: got \"%s\", want \"%s\"\n", qPrintable(got), want);
        failures++;
    }
}

int main()
{
    expectText(byteCountText(999), "999B");
    expectText(byteCountText(1000), "1000B");
    expectText(byteCountText(1023), "1023B");
    expectText(byteCountText(1024), "1.00KiB");
    expectText(byteCountText(1000000), "976.56KiB");
    expectText(byteCountText(1024 * 1024 - 1), "1023.99KiB"); // truncated, not rounded
    expectText(byteCountText(1024 * 1024), "1.00MiB");
    expectText(byteCountText(512 * 1024), "512.00KiB");
    expectText(byteCountText(1536 * 1024), "1.50MiB");
    expectText(byteCountText(5LL * 1024 * 1024 * 1024), "5.00GiB");

    expectText(elapsedTimeText(0), "0");
    expectText(elapsedTimeText(45), "45s");
    expectText(elapsedTimeText(3723), "1h,02min03s");
    expectText(elapsedTimeText(90061), "1d,01h,01min01s");

    expectText(transferRateText(500, 0), "500B/s (0B/s)");
    expectText(transferRateText(12595, 10342), "12.29KiB/s (10.09KiB/s)");
    // An average above 1 MiB/s must show, not drop to 0.
    expectText(transferRateText(3 * 1024 * 1024, 2 * 1024 * 1024), "3.00MiB/s (2.00MiB/s)");

    const QString shown = "shown before";
    const auto tr = cTranslator::translate;

    // A stop wins over every other state.
    expect(statusText(true, false, false, 0, shown) == tr(_STOPPING), "stopping: says stopping");
    expect(statusText(true, false, true, 3, shown) == tr(_STOPPING), "stopping wins over phase 3");
    expect(statusText(true, true, true, 1, shown) == tr(_STOPPING), "stopping wins over the pause");
    expect(tr(_STOPPING) == "Stopping, finishing the current transfers...", "the stopping text");

    expect(statusText(false, true, false, 0, shown) == tr(_PAUSED), "paused: says paused");
    expect(statusText(false, true, true, 3, shown) == tr(_PAUSED), "the pause wins over the parse");
    expect(tr(_PAUSED).contains("[" + tr(_MIRROR) + "]/[" + tr(_PAUSETRANSF) + "]"), "the pause names the menu that holds Pause transfer");

    expect(statusText(false, false, false, 0, shown) == tr(_RECFILES), "not parsing: receiving files");
    expect(statusText(false, false, false, 4, shown) == tr(_RECFILES), "not parsing ignores the phase");

    // hts_is_testing() phases, as httrack-library.h names them.
    expect(statusText(false, false, true, 0, shown) == tr(_PARSHTML), "phase 0: parsing HTML");
    expect(statusText(false, false, true, 1, shown) == tr(_TESTINGLINKS), "phase 1: testing links");
    expect(statusText(false, false, true, 2, shown) == tr(_PURG), "phase 2: purging");
    expect(statusText(false, false, true, 3, shown) == tr(_LCACHE), "phase 3: loading the cache");
    expect(statusText(false, false, true, 4, shown) == tr(_WAITTIME), "phase 4: waiting for the start time");
    expect(statusText(false, false, true, 5, shown) == tr(_TRDATA), "phase 5: transferring data");
    expect(statusText(false, false, true, 6, shown) == shown, "an unknown phase keeps the shown text");
    expect(statusText(false, false, true, -1, shown) == shown, "a negative phase keeps the shown text");

    return exitCode();
}
