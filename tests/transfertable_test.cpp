// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A screen reader reads every cell of a transfer row, the Skip button names its file, and an elided text shows in full as a tooltip.

#include <cstdio>
#include <QAccessible>
#include <QApplication>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QHelpEvent>
#include <QPushButton>
#include <QStandardPaths>
#include <QThread>
#include <QToolTip>
#include "httraqt.h"
#include "ProgressTab.h"
#include "progresstext.h"

namespace
{
int failures = 0;

void expect(bool ok, const char *what, const QString &got = QString())
{
    if (!ok) {
        std::printf("FAIL: %s: \"%s\"\n", what, qPrintable(got));
        failures++;
    }
}

// The text a screen reader reads for the cell at @p row and @p column.
QString spoken(QTableWidget *sheet, int row, int column)
{
    QAccessibleInterface *table = QAccessible::queryAccessibleInterface(sheet);
    QAccessibleInterface *cell = table && table->tableInterface() ? table->tableInterface()->cellAt(row, column) : nullptr;
    return cell ? cell->text(QAccessible::Name) : QString();
}

// The tooltip the table shows when the pointer rests on the cell at @p row and @p column.
QString toolTipAt(QTableWidget *sheet, int row, int column)
{
    QToolTip::hideText();
    QElapsedTimer hiding;
    hiding.start();

    while (QToolTip::isVisible() && hiding.elapsed() < 5000) { // the tooltip fades out
        QCoreApplication::processEvents();
        QThread::msleep(20);
    }

    const QPoint pos = sheet->visualRect(sheet->model()->index(row, column)).center();
    QHelpEvent event(QEvent::ToolTip, pos, sheet->viewport()->mapToGlobal(pos));
    QCoreApplication::sendEvent(sheet->viewport(), &event);
    return QToolTip::isVisible() ? QToolTip::text() : QString();
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    HTTraQt app(0, Qt::Window);
    ProgressTab *progress = static_cast<ProgressTab *>(app.widgets[4]);
    QTableWidget *sheet = progress->progressSheet;

    expect(sheet->horizontalHeaderItem(CANCEL_COLUMN) && sheet->horizontalHeaderItem(CANCEL_COLUMN)->text() == app.translate(_SKIP),
           "the Skip column header", sheet->horizontalHeaderItem(CANCEL_COLUMN) ? sheet->horizontalHeaderItem(CANCEL_COLUMN)->text() : QString());

    app.global_opt = hts_create_opt();
    app.termine = false;
    app.initSInfo();
    app.SInfo.refresh = 1;
    app.StatsBuffer[1].strStatus = app.translate(_RECEIVE);
    app.StatsBuffer[1].name = "example.com/page.html";
    app.StatsBuffer[1].file = "http://example.com/dir/page.html";
    app.StatsBuffer[1].size = 512;
    app.StatsBuffer[1].sizeTotal = 2048;
    progress->inProcessRefresh();

    for (int column = DESCR_COLUMN; column <= CANCEL_COLUMN; column++) {
        expect(!spoken(sheet, 1, column).isEmpty(), qPrintable(QString("screen reader text of column %1").arg(column)));
    }

    expect(spoken(sheet, 1, DESCR_COLUMN) == app.translate(_RECEIVE), "the operation cell", spoken(sheet, 1, DESCR_COLUMN));
    expect(spoken(sheet, 1, FILENAME_COLUMN) == "example.com/page.html", "the file cell", spoken(sheet, 1, FILENAME_COLUMN));
    expect(spoken(sheet, 1, PROGRESS_COLUMN) == "25%", "the progress cell reads the percent", spoken(sheet, 1, PROGRESS_COLUMN));
    expect(spoken(sheet, 1, SIZE_COLUMN) == "2,00KiB", "the size cell", spoken(sheet, 1, SIZE_COLUMN));

    QPushButton *skip = qobject_cast<QPushButton *>(sheet->cellWidget(1, CANCEL_COLUMN));
    QAccessibleInterface *button = skip ? QAccessible::queryAccessibleInterface(skip) : nullptr;
    const QString skipName = button ? button->text(QAccessible::Name) : QString();
    expect(skipName == app.translate(_SKIP) + " example.com/page.html", "the Skip button names its file", skipName);

    app.StatsBuffer[1].sizeTotal = -1;
    progress->inProcessRefresh();
    expect(spoken(sheet, 1, PROGRESS_COLUMN) == byteCountText(512), "a busy bar reads the bytes received", spoken(sheet, 1, PROGRESS_COLUMN));

    // An elided operation shows in full as a tooltip, and one that fits shows none.
    app.show();
    progress->show();
    QCoreApplication::processEvents();
    const QString longStatus = "ftp: " + QString("transferring a long folder name ").repeated(4);
    app.StatsBuffer[1].strStatus = longStatus;
    progress->inProcessRefresh();
    expect(toolTipAt(sheet, 1, DESCR_COLUMN) == longStatus, "tooltip of an elided operation", toolTipAt(sheet, 1, DESCR_COLUMN));
    app.StatsBuffer[1].strStatus = app.translate(_RECEIVE);
    progress->inProcessRefresh();
    expect(toolTipAt(sheet, 1, DESCR_COLUMN).isEmpty(), "tooltip of an operation that fits", toolTipAt(sheet, 1, DESCR_COLUMN));
    expect(toolTipAt(sheet, 1, FILENAME_COLUMN) == "http://example.com/dir/page.html", "tooltip of the file", toolTipAt(sheet, 1, FILENAME_COLUMN));

    // The columns keep their widths across refreshes.
    QList<int> widths;

    for (int column = DESCR_COLUMN; column <= CANCEL_COLUMN; column++) {
        widths << sheet->columnWidth(column);
    }

    app.StatsBuffer[1].strStatus = longStatus;
    app.StatsBuffer[1].sizeTotal = 1024 * 1024 * 1000;
    progress->inProcessRefresh();

    for (int column = DESCR_COLUMN; column <= CANCEL_COLUMN; column++) {
        expect(sheet->columnWidth(column) == widths[column], qPrintable(QString("width of column %1 after a refresh").arg(column)),
               QString("%1 != %2").arg(sheet->columnWidth(column)).arg(widths[column]));
    }

    hts_free_opt(app.global_opt);
    app.global_opt = NULL;

    if (failures == 0) {
        std::printf("transfertable: all checks passed\n");
    }

    return failures != 0;
}
