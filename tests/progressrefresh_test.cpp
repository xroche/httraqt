// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The progress page shows the elapsed time and both transfer rates with units, and no stop text after Stop.

#include <cstdio>
#include <QApplication>
#include <QLabel>
#include <QStandardPaths>
#include "httraqt.h"
#include "ProgressTab.h"

namespace
{
int failures = 0;

void expect(const QString &got, const char *want, const char *what)
{
    if (got != QLatin1String(want)) {
        std::printf("FAIL: %s: \"%s\" instead of \"%s\"\n", what, qPrintable(got), want);
        failures++;
    }
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[4]);

    app.global_opt = hts_create_opt();
    app.termine = 0;
    app.SInfo.refresh = 1;
    app.SInfo.stat_time = 3723;
    app.SInfo.stat_bytes = 512 * 1024;
    app.SInfo.irate = 3 * 1024 * 1024;
    app.SInfo.rate = 2 * 1024 * 1024;
    progress->inProcessRefresh();

    expect(progress->i1->text(), "1h,02min03s", "elapsed time");
    expect(progress->i4->text(), "3,00MiB/s (2,00MiB/s)", "current rate, then average");
    expect(progress->i0->text(), "512,00KiB", "bytes saved under 1 MiB");

    app.SInfo.stat_time = 59;
    app.SInfo.irate = 1023;
    app.SInfo.rate = 12583;
    progress->inProcessRefresh();

    expect(progress->i1->text(), "59s", "elapsed time under a minute");
    expect(progress->i4->text(), "1023B/s (12,28KiB/s)", "rates under and above 1 KiB/s");

    // The size column uses the counters' units, and switches unit before a value reaches 1024 of one.
    const struct {
        qint64 bytes;
        const char *text;
    } sizes[] = {{1, "1B"}, {1000, "1000B"}, {1023, "1023B"}, {1024, "1,00KiB"}, {1023999, "999,99KiB"},
        {1048575, "1023,99KiB"}, {1048576, "1,00MiB"}, {1073741823, "1023,99MiB"}, {1073741824, "1,00GiB"},
        {5LL * 1073741824, "5,00GiB"}
    };
    QLabel *size = qobject_cast<QLabel *>(progress->progressSheet->cellWidget(0, 2));

    if (!size) {
        std::printf("FAIL: the first row has no size label\n");
        return 1;
    }

    for (const auto &s : sizes) {
        app.StatsBuffer[0].sizeTotal = s.bytes;
        progress->inProcessRefresh();
        expect(size->text(), s.text, "size column");
    }

    // Stop ends the mirror at once, so the status line must not invite a second press.
    app.soft_term_requested = 1;

    for (int i = 0; i < 20; i++) {
        progress->inProcessRefresh();
        expect(progress->inforun->text(), "", "status line after Stop");
    }

    hts_free_opt(app.global_opt);
    app.global_opt = NULL;

    if (failures == 0) {
        std::printf("progressrefresh: all checks passed\n");
    }

    return failures != 0;
}
