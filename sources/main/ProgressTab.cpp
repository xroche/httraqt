/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012 by Eduard Kalinowski                                 *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; you can redistribute it and/or                *
 * modify it under the terms of the GNU Lesser General Public              *
 * License as published by the Free Software Foundation; either            *
 * version 3 of the License, or (at your option) any later version.        *
 *                                                                         *
 * HTTraQt is distributed in the hope that it will be useful, but          *
 * WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.                    *
 *                                                                         *
 * See the GNU Lesser General Public License for more details.             *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <stdio.h>
#include <stdlib.h>

#include <QtGui>
#include <QProgressBar>

#define NStatsBuffer  14

#ifdef __cplusplus
extern "C" {
#endif

// #include <htscore.h>
#include <httrack-library.h>
#include <htsopt.h>

    extern int hts_is_parsing(httrackp *opt, int flag);
    extern int hts_setpause(httrackp *opt, int flag);
    extern int hts_is_testing(httrackp *opt);
    extern int hts_is_exiting(httrackp *opt);

#ifdef __cplusplus
}
#endif



#include "includes/ProgressTab.h"
#include "includes/httraqt.h"

extern HTTraQt* mainWidget;


ProgressTab::ProgressTab(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);

    mainWidget->global_opt = NULL;
//
}


void ProgressTab::translate()
{
    int maxRows = 32;//mainWidget->maxConnections;
    tableWidget->setColumnCount(3);
    tableWidget->setColumnHidden(4 , true);
    tableWidget->setRowCount(maxRows);

    l_process->setText(translateString(_INPROGRESS));
    groupBox->setTitle(translateString(_INFO));
    l_saved->setText(translateString(_BYTESSAVED));
    l_time->setText(translateString(_TIME));
    l_rate->setText(translateString(_TRRATE));
    l_actconn->setText(translateString(_CONNECTIONS));
    l_scanned->setText(translateString(_LINKSSCANNED));
    l_written->setText(translateString(_FILESWR));
    l_updated->setText(translateString(_FILESUP));
    l_errors->setText(translateString(_ERRORS));

    QStringList horzHeaders;
    horzHeaders << translateString(_OP) << QString(translateString(_FILE) +"/"+ translateString(_PROGR)) << translateString(_SIZE) << translateString(_PAUSE) <<translateString(_CANCEL);
    tableWidget->setHorizontalHeaderLabels(horzHeaders);
    tableWidget->setColumnWidth(0, 120);
    tableWidget->setColumnWidth(1, 300);
    tableWidget->setColumnWidth(2, 70);
//     tableWidget->setColumnWidth(3, 70);

    for (int i = 0; i < maxRows; i++) {
//     tableWidget->setRowHight( i, 25 );
        tableWidget->setCellWidget(i, 0, new QLabel());

        QProgressBar* pb = new QProgressBar();
        pb->setRange(0, 1000);
        tableWidget->setRowHeight(i, 20);
        tableWidget->setCellWidget(i, 1, pb);

        tableWidget->setCellWidget(i, 2, new QLabel());
//         tableWidget->setCellWidget( i, 2, new QPushButton("")); // for pause
//         tableWidget->setCellWidget( i, 3, new QPushButton(""));// for calcel
    }

    for (int i = 0; i< 32; i++) {
        tableWidget->setRowHidden(i, (i>=mainWidget->maxConnections));
    }
}


// Refresh
void ProgressTab::update()
{
    if (mainWidget->global_opt == NULL) {
        return;
    }

    mainWidget->mutex.lock();

    if (!mainWidget->termine) {
        if (mainWidget->SInfo.refresh) {
            hts_is_parsing(mainWidget->global_opt, 0);        // refresh demandé si en mode parsing
            // while(INFILLMEM_LOCKED) Sleep(10);    // attendre au cas où
            if (!mainWidget->termine)
                inProcessRefresh();        // on refresh!
        }
        mainWidget->SInfo.ask_refresh=1;
    }

    mainWidget->mutex.unlock();
}


// touche escape
// void Cinprogress::OnEscape()
// {
//     OnStopall();
// }


void ProgressTab::onStopAll()
{
    if (QMessageBox::question(this, "Stop?", translateString("Stop HTTraQt?"), QMessageBox::Ok|QMessageBox::Cancel)==QMessageBox::Ok) {
        hts_setpause(mainWidget->global_opt, 0);
        if (mainWidget->soft_term_requested)
            mainWidget->termine_requested=1;
        else {
            mainWidget->soft_term_requested=1;
//             qDebug() << "hts_request_stop shubaduba";
            hts_request_stop(mainWidget->global_opt, 0);
        }
    }
}


void ProgressTab::inProcessRefresh()
{
    static int toggle = 0;

    if (!((!mainWidget->termine) && (!mainWidget->termine_requested))) {
        return;
    }

    if (!mainWidget->SInfo.refresh) {
        return;
    }

    int icn;
    icn = false;//IsIconic();
    QString lnk;

    if (mainWidget->SInfo.stat_back) {
        lnk.sprintf("%d/%d (+%d)", mainWidget->SInfo.lien_n, mainWidget->SInfo.lien_tot - 1, mainWidget->SInfo.stat_back);
    } else {
        lnk.sprintf("%d/%d", mainWidget->SInfo.lien_n, mainWidget->SInfo.lien_tot - 1);
    }

    // Iconmodus
//     if (icn) {
//         return;
//     }

    int parsing = 0;

    if (!mainWidget->soft_term_requested) {
        if (!hts_setpause(mainWidget->global_opt, -1)) {
            if (!(parsing = hts_is_parsing(mainWidget->global_opt, -1))) {
                inforun->setText(translateString(_RECFILES));
            } else {
                switch (hts_is_testing(mainWidget->global_opt)) {
                    case 0:
                        inforun->setText(translateString(_PARSHTML));
                        break;
                    case 1:
                        inforun->setText(translateString(_TESTINGLINKS));
                        break;
                    case 2:
                        inforun->setText(translateString(_PURG));
                        break;
                    case 3:
                        inforun->setText(translateString(_LCACHE));
                        break;
                    case 4:
                        inforun->setText(translateString(_WAITTIME));
                        break;
                    case 5:
                        inforun->setText(translateString(_TRDATA));
                        break;
                }
            }
        } else {
            if (((toggle++) / 5) % 2) {
                inforun->setText(translateString(_PAUSED));
            } else {
                inforun->setText("");
            }
        }
    } else {
        if (((toggle++) / 5) % 2) {
            inforun->setText(translateString(_STOPNOW));
        } else {
            inforun->setText("");
        }
    }

    if (mainWidget->SInfo.stat_time > 0) {
        QString st = QString::number(mainWidget->SInfo.stat_time);
        i1->setText(st);        // time
    } else {
        QString st = QString::number(mainWidget->SInfo.stat_time);
        i1->setText(st);          // time
    }

    float mbytes = mainWidget->SInfo.stat_bytes / 1e6;

    if (mbytes > 1.0) {
        i0->setText(QString().sprintf("%.2f MB", mbytes));       // bytes
    } else {
        i0->setText(QString::number(mainWidget->SInfo.stat_bytes));
    }

    i2->setText(lnk);    // scanned

    if (mainWidget->SInfo.stat_nsocket > 0 && mainWidget->SInfo.stat_nsocket< 32) {
        QString st = QString::number(mainWidget->SInfo.stat_nsocket);
        i3->setText(st);          // socks
    } else {
        i3->setText("none");       // wait
    }

    QString st;

    if (mainWidget->SInfo.rate < 0 || mainWidget->SInfo.rate > 1e6)
        mainWidget->SInfo.rate = 0;

    st.sprintf("%d (%d)", mainWidget->SInfo.irate, mainWidget->SInfo.rate);

    i4->setText(st);    // rate

    i5->setText(QString::number(mainWidget->SInfo.stat_errors));

    i6->setText(QString::number(mainWidget->SInfo.stat_written));

    QString tempo;
    int pc = 0;

    if (mainWidget->SInfo.stat_written) {
        pc = (int)((mainWidget->SInfo.stat_updated * 100) / (mainWidget->SInfo.stat_written));
    }

    if (pc) {
        tempo.sprintf("%d (%d%%)", mainWidget->SInfo.stat_updated, pc);
    } else {
        tempo.sprintf("%d", mainWidget->SInfo.stat_updated);
    }

    i7->setText(tempo);

    int i;
    for (i = 0; i < NStatsBuffer; i++) {
        TStamp stotal = (TStamp) mainWidget->StatsBuffer[i].sizetot;
        QLabel *ti = (QLabel*)tableWidget->cellWidget(i, 2);

        if (stotal > 0) {
            TStamp d = ((TStamp) mainWidget->StatsBuffer[i].size * 1000);
            d = d / stotal;

            mainWidget->StatsBuffer[i].offset = (int) d;

            if (stotal != 8192) {
                if (stotal < 1024.0*1024.0) {
                    ti->setText(QString().sprintf("%.2f kB", stotal/1024.0));
                }
                if (stotal < 1024.0*1024.0*1024.0) {
                    ti->setText(QString().sprintf("%.2f MB", stotal/(1024.0*1024.0)));
                } else {
                    ti->setText(QString().sprintf("%.2f GB", stotal/(1024.0*1024.0*1024.0)));
                }
            }
//             else
//                 ti->setText("");
        } else {
            mainWidget->StatsBuffer[i].offset = 0;
            ti->setText("");
        }

        QProgressBar *p = (QProgressBar *) tableWidget->cellWidget(i, 1);
        p->setValue(mainWidget->StatsBuffer[i].offset);
    }


    i = 0;
    for (; i < NStatsBuffer; i++) {

        QString st, spfad;
        QLabel *ti;
        st = mainWidget->StatsBuffer[i].state; // state
        st.replace("&", "&&");
        ti = (QLabel*)tableWidget->cellWidget(i, 0);
        ti->setText(st);

        st = mainWidget->StatsBuffer[i].name; // name or file
        st.replace("&", "&&");

        QProgressBar *p = (QProgressBar *) tableWidget->cellWidget(i, 1);
//       p->setHidden ( !mainWidget->StatsBuffer[i].actived );
        p->setFormat(st);

//         ti = (QLabel*)tableWidget->cellWidget(i, 1);
//         ti->setText(st);

        spfad = mainWidget->StatsBuffer[i].file;
        spfad.replace("&", "&&");
        ti->setToolTip(spfad);
#if 0
        if (((mainWidget->StatsBuffer[i].state).length()==0) != (mainWidget->StatsBuffer[i].actived)) {
            mainWidget->StatsBuffer[i].actived=!mainWidget->StatsBuffer[i].actived;
            if (!mainWidget->StatsBuffer[i].actived)
                inprogress->element[3][i]->ModifyStyle(WS_DISABLED,0);
            else
                inprogress->element[3][i]->ModifyStyle(0,WS_DISABLED);
            inprogress->element[3][i]->RedrawWindow();
        }
#endif
    }

//     } else { // no information on gui
    //
//     qDebug() << "parsing";
//   qDebug() << "parsing inProcessRefresh" << mainWidget->maxConnections;
//         if (parsing){
//             QProgressBar *p = (QProgressBar *)tableWidget->cellWidget(0, 2);
//             disconnect(p, SIGNAL(valueChanged(int)), this, SLOT(changeCollectionPane(QTreeWidgetItem*, int)));
//             p->reset();
//             p->setValue (0);
//         }
    /*
            QLabel *ti;
            ti = (QLabel*)tableWidget->cellWidget(0, 0);
    //     qDebug() << "sca";
            ti->setText(translateString("scanning"));
            ti = (QLabel*)tableWidget->cellWidget(0, 1);

            ti->setText(mainWidget->StatsBuffer[0].name);*/

//     }

// emit (toggleParse());
//   } // end of iconmodus

    static QString last_info = "";

    QString info;
    QTableWidgetItem * ti;

    if ((mainWidget->SInfo.stat_nsocket == -1)) {
        ti = tableWidget->item(0, 0);

        if (ti == NULL) {
            return;
        }

        ti->setText(translateString("Waiting for specific hour to start"));

//         QProgressBar *p = (QProgressBar *) tableWidget->cellWidget(1, 3);
//         p->setRange(0, mainWidget->SInfo.ft);
//         p->setValue(mainWidget->SInfo.ft - mainWidget->SInfo.stat_time);     // temps restant

        if (icn /*&& ( !this_CSplitterFrame->iconifie )*/) {    // minimise mais pas en icone
            info.sprintf("[%d s]", mainWidget->SInfo.stat_time);
        } else {
            info =  translateString("Mirror waiting [%d seconds]");
            info.replace("%d", QString::number(mainWidget->SInfo.stat_time));
        }
    } else {
        if (icn) {    // iconmodus
            info = QString("[" +  lnk + "]");
        } else {
            QString byteb;
            if (mainWidget->SInfo.stat_bytes > 1e6) {
                byteb = QString().sprintf("%.2f MB", mainWidget->SInfo.stat_bytes/1e6);       // bytes
            } else {
                byteb = QString().sprintf("%d B", mainWidget->SInfo.stat_bytes);
            }
            info = translateString("Site mirroring in progress [%s, %s]");

            if (byteb.length() > 0) {
                info.replace("%s,", QString(lnk + ","));
                info.replace("%s", QString(byteb));
            } else {
                info.replace(", %s", lnk);
            }
        }
    }

    if (info != last_info) {    /* a change */
        if (info.length() > 0) {
            last_info = info;
            mainWidget->setWindowTitle(last_info);
        }
    }
}



