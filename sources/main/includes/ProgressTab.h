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

class HTTraQt;
class QEvent;
class QObject;
class QPushButton;
class QResizeEvent;
class QTabWidget;

class ProgressTab: public QWidget, public Ui::ProgressTab, public cTranslator
{
        Q_OBJECT
    public:
        ProgressTab(QWidget *parent = nullptr, Qt::WindowFlags fl = Qt::WindowType::Widget);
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
        /// Scrolls the log back to the start of its lines each time it is shown.
        bool eventFilter(QObject *watched, QEvent *event) override;
        void resizeEvent(QResizeEvent *event) override;
        /// Ends the pause emphasis, because a mirror can end paused before the next refresh.
        /// Forgets what screen readers heard when the page alone hides, because the mirror ended.
        void hideEvent(QHideEvent *event) override;

    private:
        Emphasis *pauseEmphasis;
        enum class HeardState { Running, Paused, Stopping };
        /// Which mirror state did screen readers hear last?
        HeardState heardState = HeardState::Running;
        /// Were screen readers told that the mirror has errors?
        bool heardErrors = false;
        /// Fits the columns to the page width, keeping the Skip column as wide as its button.
        void sizeColumns();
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
        bool scanningShown = false; // row 0 showed the parse at the last refresh

};

#endif
