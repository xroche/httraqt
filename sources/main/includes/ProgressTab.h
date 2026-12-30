/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2017 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; may be distributed and/or modified under the  *
 * terms of the GNU General Public License version 3 as published by the   *
 * Free Software Foundation and appearing in the file LICENSE_GPLv3        *
 * included in the packaging of this file.                                 *
 *                                                                         *
 * This program is distributed in the hope that it will be useful,         *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of          *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           *
 * GNU General Public License for more details.                            *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#ifndef PROCESSTABULATOR_H
#define PROCESSTABULATOR_H

#include <QWidget>
#include <QString>
#include <QStandardItemModel>
#include <QVector>

#include "emphasis.h"
#include "httraqt.h"
#include "ui_ProgressTab.h"


/// The columns of the transfer list.
enum ProgressColumn {
    DESCR_COLUMN,
    FILENAME_COLUMN,
    PROGRESS_COLUMN,
    SIZE_COLUMN,
    CANCEL_COLUMN,
};

/// The item data of the progress column: the bar's value, its maximum (0 for a busy bar), and whether the mirror is paused.
enum ProgressRole {
    BarValueRole = Qt::UserRole,
    BarMaximumRole,
    BarPausedRole,
};

class HTTraQt;
class QEvent;
class QObject;
class QPushButton;
class QTableWidgetItem;
class QTabWidget;

class ProgressTab: public QWidget, public Ui::ProgressTab, public cTranslator
{
        Q_OBJECT
    public:
        ProgressTab(QWidget *parent = 0, Qt::WindowFlags fl = Qt::WindowType::Widget);
        void translateTab();
        void inProcessRefresh();
        /// Shows the log lines and failed links the engine queued since the last call.
        void showLog();
        void clearLog();
        /// Moves the Log and Failed links pages from @p from to @p to, and hides @p to while it is empty.
        void moveLogPages(QTabWidget *from, QTabWidget *to);

    public slots:
        /// Opens the details window of the transfer on row @p row, unless the row is empty or @p column is the cancel button.
        void showTransfer(int row, int column);
        /// Refreshes the page from the engine's state. It hides QWidget::update().
        void update();

    private slots:
        void cancelDwnload();

    protected:
        /// Scrolls the log back to the start of its lines each time it is shown, and refits the transfer columns when the table resizes.
        bool eventFilter(QObject *watched, QEvent *event) override;
        /// Refits the columns when the font or the style changes.
        void changeEvent(QEvent *event) override;
        /// Ends the pause emphasis, because a mirror can end paused before the next refresh.
        void hideEvent(QHideEvent *event) override;

    private:
        Emphasis *pauseEmphasis;
        /// Sizes the fixed columns from the font and their texts, then fits them to the table with fitColumns().
        void sizeColumns();
        /// Narrows the bar, then the operation, when the fixed columns leave the file column too little width, so Skip stays on screen.
        void fitColumns();
        /// Sets the text of the cell at @p row and @p column, unless it already shows it.
        void setCellText(int row, int column, const QString &text);
        /// Sets the bar of @p row to @p value of @p maximum, and reads @p busyText when @p maximum is 0.
        void setBar(int row, int value, int maximum, const QString &busyText = QString());
        /// Names the Skip button of @p row after the file of that row.
        void nameSkipButton(int row);
        /// Shows or hides the Skip button of @p row, and gives its cell the button's name only while it shows.
        void showSkipButton(int row, bool shown);
        /// Gives the log view the empty-log text as its description while it has no lines.
        void describeEmptyLog();
        /// Sets the tray icon tooltip to @p text unless it already shows it.
        void setTrayToolTip(const QString &text);
        /// Sets the status line, and returns the parse's percent done, or 0 when not parsing, @p paused or stopping.
        int updateStatusLine(bool paused);
        /// Shows the counters, with @p lnk as the link count.
        void updateCounters(const QString &lnk);
        /// Shows the transfer rows with the parse's @p parsePercent on row 0 when it is not 0, and greys the bars when @p paused.
        void updateTransferRows(int parsePercent, bool paused);
        /// Shows the progress in the title, or in the tray tooltip when @p isIconic.
        void updateTitle(const QString &lnk, bool isIconic);

        HTTraQt* mainWindow;
        QVector<QPushButton*> cancelButtons;
        int fittedOperation = 0; // the operation column's width from the font, before fitColumns()
        int fittedProgress = 0; // the same for the progress column
        bool scanningShown = false; // row 0 showed the parse at the last refresh

};

#endif
