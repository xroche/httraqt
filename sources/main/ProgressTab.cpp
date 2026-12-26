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

#include <stdio.h>
#include <stdlib.h>

#include <QtGui>
#include <QProgressBar>
#include <QTableView>
#include <QPushButton>
#include <QMutexLocker>
#include <QScrollBar>
#include <QTimer>

#ifndef NStatsBuffer
#define NStatsBuffer  14
#endif

#ifdef __cplusplus
extern "C" {
#endif


// #include <htscore.h>
#include "httrack-library.h"
#include "htsopt.h"

#ifdef __cplusplus
}
#endif


#define DESCR_COLUMN    0
#define FILENAME_COLUMN 1
#define SIZE_COLUMN     2
#define CANCEL_COLUMN   3

#include "includes/httraqt.h"
#include "includes/ProgressTab.h"
#include "includes/TransferDialog.h"
#include "includes/transferrow.h"
#include "includes/progresstext.h"
#include "includes/droppedurls.h"
#include "includes/stoprequest.h"

// Sets @p page's tab title in whichever tab widget holds it, since the end page borrows the log tabs.
static void setPageTitle(QWidget *page, const QString &title)
{
    for (QWidget *w = page->parentWidget(); w != nullptr; w = w->parentWidget()) {
        if (QTabWidget *tabs = qobject_cast<QTabWidget *>(w)) {
            tabs->setTabText(tabs->indexOf(page), title);
            return;
        }
    }
}


ProgressTab::ProgressTab(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);
    this->mainWindow->global_opt = NULL;

    progressSheet->setColumnCount(4);
    progressSheet->setRowCount(NStatsBuffer);
    logView->setMaximumBlockCount(EngineLog::capacity);

    UrlDropFilter *drop = new UrlDropFilter(this, UrlDropFilter::FilesLinksAndText, [this](const QStringList & urls) {
        // Ask after the drop returns, so the question does not block the drag source.
        QTimer::singleShot(0, this->mainWindow, [p = this->mainWindow, urls]() {
            p->addDroppedUrls(urls);
        });
    });
    drop->enabled = [this]() {
        return mirrorStoppable(this->mainWindow->global_opt, this->mainWindow->termine, this->mainWindow->soft_term_requested != 0);
    };
    installEventFilter(drop);
    setAcceptDrops(true);
    logView->installEventFilter(this);

    QPalette palette1;
    palette1.setColor(QPalette::ButtonText, Qt::red);

    for (int i = 0; i < NStatsBuffer; i++) {
        progressSheet->setCellWidget(i, 0, new QLabel());

        QProgressBar* pb = new QProgressBar();
        pb->setRange(0, 1000);
        progressSheet->setCellWidget(i, 1, pb);

        progressSheet->setCellWidget(i, 2, new QLabel());

        QPushButton *nb;
        nb = new QPushButton();
        nb->setPalette(palette1);
        nb->setHidden(true);
        cancelButtons << nb;

        progressSheet->setCellWidget( i, 3, nb);// for cancelButtons
        progressSheet->setRowHeight(i, qMax(20, nb->sizeHint().height() + 1)); // the grid line takes one pixel

        connect(nb, SIGNAL(pressed()), this, SLOT(cancelDwnload()));
    }

    connect(progressSheet, SIGNAL(cellClicked(int, int)), this, SLOT(showTransfer(int, int)));
}


void ProgressTab::resizeEvent(QResizeEvent *)
{
    sizeColumns();
}


void ProgressTab::sizeColumns()
{
    int tableWidth = width();
    progressSheet->setColumnWidth(0, tableWidth * 0.12);
    progressSheet->setColumnWidth(1, tableWidth * 0.50);
    progressSheet->setColumnWidth(2, tableWidth * 0.14); // for size, "1023,99MiB" included
    progressSheet->setColumnWidth(3, qMax(int(tableWidth * 0.10), cancelButtons.first()->sizeHint().width() + 1)); // for "cancel" button
}


void ProgressTab::translateTab()
{
    l_process->setText(translate(_INPROGRESS) + " " + mainWindow->currentProject);
    l_saved->setText(translate(_BYTESSAVED));
    l_time->setText(translate(_TIME));
    l_rate->setText(translate(_TRRATE));
    l_actconn->setText(translate(_CONNECTIONS));
    l_scanned->setText(translate(_LINKSSCANNED));
    l_written->setText(translate(_FILESWR));
    l_updated->setText(translate(_FILESUP));
    l_errors->setText(translate(_ERRORS));
    logView->setPlaceholderText(translate(_LOG_EMPTY));
    tabWidget->setTabText(tabWidget->indexOf(tabWidgetPage1), translate(_PROGR));
    setPageTitle(tabLog, translate(_LOG));
    setPageTitle(tabFailed, translate(_FAILED_LINKS));
    failedSheet->setHorizontalHeaderLabels({translate(_URL), translate(_REASON)});

    for (int i = 0; i < cancelButtons.count(); i++) {
        cancelButtons[i]->setText(translate(_SKIP));
        cancelButtons[i]->setToolTip(translate(i == 0 ? _SKIP_PARSE_TIP : _SKIP_TIP)); // row 0 also stops a parse
    }

    sizeColumns(); // a longer translation of SKIP needs a wider column

    QStringList horzHeaders;
    horzHeaders << translate(_OP)
                << QString(translate(_FILE) + "/" + translate(_PROGR))
                << translate(_SIZE)
                << "";

    progressSheet->setHorizontalHeaderLabels(horzHeaders);
}


void ProgressTab::showTransfer(int row, int column)
{
    if (column == CANCEL_COLUMN) {
        return;
    }

    HTTraQt *const main = mainWindow;
    auto activeRows = [main]() {
        QVector<t_StatsBuffer> rows;
        QMutexLocker lock(&main->mutex);

        for (const t_StatsBuffer &r : main->StatsBuffer) {
            if (!r.strStatus.isEmpty()) {
                rows << r;
            }
        }

        return rows;
    };

    mainWindow->mutex.lock();
    const bool active = !mainWindow->StatsBuffer[row].strStatus.isEmpty();
    const QString key = transferKey(mainWindow->StatsBuffer[row]);
    mainWindow->mutex.unlock();

    if (!active) {
        return;
    }

    TransferDialog *dialog = new TransferDialog(activeRows, key, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}


void ProgressTab::cancelDwnload()
{
    if (mainWindow->global_opt == NULL) {
        return;
    }

    QObject *p;
    p = sender();

    for(int i = 0; i < cancelButtons.count(); ++i) {
        if (p == cancelButtons[i]) {
            if (skipParse(mainWindow->global_opt, i, scanningShown)) {
                break;
            }

            // A refused cancel needs no action.
            hts_boolean queued = hts_cancel_transfer(mainWindow->global_opt, mainWindow->StatsBuffer[i].slot,
                                                     mainWindow->StatsBuffer[i].id);
            Q_UNUSED(queued);
            break;
        }
    }
}


bool ProgressTab::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == logView && event->type() == QEvent::Show) {
        // Showing a log that got text while hidden scrolls it to the end of the longest line.
        QTimer::singleShot(0, logView, [this]() {
            logView->horizontalScrollBar()->setValue(0);
        });
    }

    return QWidget::eventFilter(watched, event);
}

void ProgressTab::showLog()
{
    const EngineLog::Batch batch = mainWindow->engineLog.take();

    for (const EngineLog::Line &line : batch.lines) {
        logView->appendPlainText(EngineLog::format(line));
    }

    for (const EngineLog::FailedLink &link : batch.failed) {
        if (failedSheet->rowCount() >= EngineLog::capacity) {
            failedSheet->removeRow(0);
        }

        const int row = failedSheet->rowCount();
        failedSheet->insertRow(row);
        failedSheet->setItem(row, 0, new QTableWidgetItem(link.url));
        failedSheet->setItem(row, 1, new QTableWidgetItem(link.reason));
    }
}


void ProgressTab::clearLog()
{
    logView->clear();
    failedSheet->setRowCount(0);
}


void ProgressTab::moveLogPages(QTabWidget *from, QTabWidget *to)
{
    for (QWidget *page : {static_cast<QWidget *>(tabLog), static_cast<QWidget *>(tabFailed)}) {
        const int i = from->indexOf(page);

        if (i >= 0) {
            const QString title = from->tabText(i);
            from->removeTab(i);
            to->addTab(page, title);
        }
    }

    to->setVisible(to->count() > 0);
}


void ProgressTab::setTrayToolTip(const QString &text)
{
    // The page refreshes ten times a second, and the tooltip rarely changes.
    if (mainWindow->trayIcon->toolTip() != text) {
        mainWindow->trayIcon->setToolTip(text);
    }
}


// Refresh
void ProgressTab::update()
{
    showLog();

    if (mainWindow->global_opt == NULL) {
        return;
    }

    mainWindow->mutex.lock();

    pollEngine();

    if (!mainWindow->termine) {
        if (mainWindow->SInfo.refresh) {
            hts_is_parsing(mainWindow->global_opt, 0);        // refresh while parsing

            // while(INFILLMEM_LOCKED) Sleep(10);    // attendre au cas où
            if (!mainWindow->termine) {
                inProcessRefresh();    // on refresh!
            }
        }
    }

    mainWindow->mutex.unlock();
}


void ProgressTab::inProcessRefresh()
{
    static int toggle = 0;

    if (mainWindow->termine) {
        return;
    }

    if (!mainWindow->SInfo.refresh) {
        return;
    }

    QString lnk;

    l_process->setText(translate(_INPROGRESS) + " " + mainWindow->currentProject);


    if (mainWindow->SInfo.stat_back) {
        lnk = QString::asprintf("%d/%d (+%d)", mainWindow->SInfo.lien_n, mainWindow->SInfo.lien_tot - 1, mainWindow->SInfo.stat_back);
    } else {
        lnk = QString::asprintf("%d/%d", mainWindow->SInfo.lien_n, mainWindow->SInfo.lien_tot - 1);
    }


    // trayIcon stays null when the desktop has no system tray.
    bool isIconic = mainWindow->trayIcon != nullptr && mainWindow->trayIcon->isVisible();

    // not Iconmodus
    if (isIconic == false) {
        bool parsing = false;

        if (!mainWindow->soft_term_requested) {
            if (!hts_setpause(mainWindow->global_opt, -1)) {
                if (!(parsing = hts_is_parsing(mainWindow->global_opt, -1))) {
                    inforun->setText(translate(_RECFILES));
                } else {
                    switch (hts_is_testing(mainWindow->global_opt)) {
                        case 0:
                            inforun->setText(translate(_PARSHTML));
                            break;

                        case 1:
                            inforun->setText(translate(_TESTINGLINKS));
                            break;

                        case 2:
                            inforun->setText(translate(_PURG));
                            break;

                        case 3:
                            inforun->setText(translate(_LCACHE));
                            break;

                        case 4:
                            inforun->setText(translate(_WAITTIME));
                            break;

                        case 5:
                            inforun->setText(translate(_TRDATA));
                            break;
                    }
                }
            } else {
                if (((toggle++) / 5) % 2) {
                    inforun->setText(translate(_PAUSED));
                } else {
                    inforun->setText("");
                }
            }
        } else {
            // The mirror ends at once, so there is nothing left to press.
            inforun->setText("");
        }

        i1->setText(elapsedTimeText(mainWindow->SInfo.stat_time));

        i0->setText(byteCountText(mainWindow->SInfo.stat_bytes));

        i2->setText(lnk);    // scanned

        if (mainWindow->SInfo.stat_nsocket > 0 /*&& mainWindow->SInfo.stat_nsocket < 32*/) {
            QString st = QString::number(mainWindow->SInfo.stat_nsocket);
            i3->setText(st);          // socks
        } else {
            i3->setText("none");       // wait
        }

        i4->setText(transferRateText(mainWindow->SInfo.irate, mainWindow->SInfo.rate));

        i5->setText(QString::number(mainWindow->SInfo.stat_errors));

        i6->setText(QString::number(mainWindow->SInfo.stat_written));

        QString tempo;
        int pc = 0;

        if (mainWindow->SInfo.stat_written) {
            pc = (int)((mainWindow->SInfo.stat_updated * 100) / (mainWindow->SInfo.stat_written));
        }


        if (pc) {
            tempo = QString::asprintf("%d (%d%%)", mainWindow->SInfo.stat_updated, pc);
        } else {
            tempo = QString::asprintf("%d", mainWindow->SInfo.stat_updated);
        }

        i7->setText(tempo);

        {
            {
                for(int i = 0; i < NStatsBuffer; i++) {
                    if (mainWindow->StatsBuffer[i].sizeTotal > 0) {
                        TStamp d = ((TStamp) mainWindow->StatsBuffer[i].size * 1000);
                        d = d / ((TStamp) mainWindow->StatsBuffer[i].sizeTotal);
                        mainWindow->StatsBuffer[i].offset = (int) d;

                        QLabel *tsize = (QLabel*) progressSheet->cellWidget(i, SIZE_COLUMN);
                        tsize->setText(byteCountText(mainWindow->StatsBuffer[i].sizeTotal));
                    } else {
                        mainWindow->StatsBuffer[i].offset = 0;
                    }
                }
            }

            if (!parsing) {
                QProgressBar *p;
                p = (QProgressBar *) progressSheet->cellWidget(0, FILENAME_COLUMN);
                p->setRange(0, 1000);

                p = (QProgressBar *) progressSheet->cellWidget(0, FILENAME_COLUMN);
                p->setValue(mainWindow->StatsBuffer[0].offset);
            }

            for (int j = 1; j < NStatsBuffer; j++) {
                QProgressBar *p;
                p = (QProgressBar *) progressSheet->cellWidget(j, FILENAME_COLUMN);
                p->setRange(0, 1000);

                p = (QProgressBar *) progressSheet->cellWidget(j, FILENAME_COLUMN);
                p->setValue(mainWindow->StatsBuffer[j].offset);
            }

            scanningShown = parsing != 0;

            // redraw en boucle
            {
                int i = 0;

                if (parsing) {
                    i++;
                }

                for( ; i < NStatsBuffer; i++) {
                    QString st;
                    QLabel *ti = (QLabel*) progressSheet->cellWidget(i, DESCR_COLUMN);
                    st = mainWindow->StatsBuffer[i].strStatus;
                    st.replace("&", "&&");

                    if (st.length() == 0) {
                        progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(true);

                        if (progressSheet->isRowHidden(i) == false) {
                            progressSheet->setRowHidden(i, true);
                        }
                    } else {
                        progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(false);

                        if (progressSheet->isRowHidden(i) == true) {
                            progressSheet->setRowHidden(i, false);
                        }

                        ti->setText(st);

                        QProgressBar *p;
                        p = (QProgressBar *) progressSheet->cellWidget(i, FILENAME_COLUMN);
                        st = mainWindow->StatsBuffer[i].name;
                        st.replace("&", "&&");
                        p->setFormat( st);

                        st = mainWindow->StatsBuffer[i].file;
                        st.replace("&", "&&");
                        p->setToolTip(st);


                        if ((mainWindow->StatsBuffer[i].strStatus.length() == 0) != (mainWindow->StatsBuffer[i].actived)) {
                            mainWindow->StatsBuffer[i].actived = !mainWindow->StatsBuffer[i].actived;

                            if (!mainWindow->StatsBuffer[i].actived) {
                                progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(true);
                            } else {
                                progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(false);
                            }
                        }

                        /*      } else {

                                  progressSheet->cellWidget(i, CANCEL_COLUMN)->setHidden(true);
                              }*/
                    }
                }
            }
            //
        }

        /* else*/
        if (parsing) {  // parsing
            //
            QProgressBar *p;
            p = (QProgressBar *) progressSheet->cellWidget(0, FILENAME_COLUMN);
            p->setRange(0, 100);
            p->setValue(parsing);

            QLabel *ti = (QLabel*) progressSheet->cellWidget(0, DESCR_COLUMN);
            ti->setText(translate(_SCANNING));

            p = (QProgressBar *) progressSheet->cellWidget(0, FILENAME_COLUMN);
            p->setFormat(mainWindow->StatsBuffer[0].name);

        }
    }


    QString info;

    if (mainWindow->SInfo.stat_nsocket == -1) {
        QProgressBar *bar = (QProgressBar *) progressSheet->cellWidget(0, FILENAME_COLUMN);
        bar->setFormat(translate(_WAITSPECHOUR));
        bar->setRange(0, qMax(mainWindow->SInfo.ft, 1));
        bar->setValue(qBound(0, mainWindow->SInfo.ft - mainWindow->SInfo.stat_time, bar->maximum()));
        progressSheet->setRowHidden(0, false);

        if (isIconic == true /*&& ( !this_CSplitterFrame->iconifie )*/) {    // minimized, but not to the tray
            info = QString::asprintf("[%d s]", mainWindow->SInfo.stat_time);
            setTrayToolTip(info);
        } else {
            info =  translate(_MIRRWAIT);
            info.replace("%d", QString::number(mainWindow->SInfo.stat_time));
        }

    } else {
        if (isIconic == true ) {    // iconmodus
            info = QString("[" +  lnk + "]");
            setTrayToolTip(info);
        } else {
            info = translate(_MIRRINPROGRESS);
            info.replace("%s,", QString(lnk + ","));
            info.replace("%s", byteCountText(mainWindow->SInfo.stat_bytes));
        }
    }

    if (!info.isEmpty()) {
        mainWindow->showTitle(info);
    }
}



