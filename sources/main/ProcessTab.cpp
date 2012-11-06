/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012 by Eduard Kalinowski                                 *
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



#include "includes/ProcessTab.h"
#include "includes/httraq.h"

extern httraq* mainWidget;


ProcessTab::ProcessTab(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);
//   mainWidget =  (httraq*) parent->parent();

    guiText[0] = l_process->text();
    guiText[1] = groupBox->title(); // infos
    guiText[2] = l_saved->text();
    guiText[3] = l_time->text();
    guiText[4] = l_rate->text();
    guiText[5] = l_actconn->text();
    guiText[6] = l_scanned->text();
    guiText[7] = l_written->text();
    guiText[8] = l_updated->text();
    guiText[9] = l_errors->text();
    guiText[10] = groupBox_2->title(); // table

    connect(groupBox_2, SIGNAL(toggled(bool)), this, SLOT(toggleParse()));
}

void ProcessTab::translate()
{
    int maxRows = mainWidget->maxConnections;
    tableWidget->setColumnCount(3);
    tableWidget->setColumnHidden(4 , true);
    tableWidget->setRowCount(maxRows);

//   qDebug() << "max=" << mainWidget->maxConnections;
    QStringList horzHeaders;
    horzHeaders << translateString("Operation") << translateString("File") << translateString("Progress") << translateString("Cancel");
    tableWidget->setHorizontalHeaderLabels(horzHeaders);
    tableWidget->setColumnWidth(0, 70);
    tableWidget->setColumnWidth(1, 300);
    tableWidget->setColumnWidth(2, 120);
//     tableWidget->setColumnWidth(3, 70);

    for (int i = 0; i < maxRows; i++) {
//     tableWidget->setRowHight( i, 25 );
        QProgressBar* pb = new QProgressBar();
        pb->setRange(0, 1000);
        tableWidget->setRowHeight(i, 20);
        tableWidget->setCellWidget(i, 2, pb);
        tableWidget->setCellWidget(i, 0, new QLabel());
        tableWidget->setCellWidget(i, 1, new QLabel());
//     tableWidget->setCellWidget ( i, 3, new QPushButton ( "Cancel" ) );
    }

// disconnect( tableWidget/*, SIGNAL( cellChanged( int, int ) )*//*, this, SLOT( calculator() )*/ );

}

void ProcessTab::toggleParse()
{
}

void ProcessTab::inProcessRefresh()
{
//   QString strc, strc2;
    static int toggle = 0;
    // WHTT_LOCK(); // deja fait

    if (!((!mainWidget->termine) && (!mainWidget->termine_requested))) {
        return;
    }

    if (!mainWidget->SInfo.refresh) {
        return;
    }

// qDebug() << "process";
    // INREDRAW_LOCKED=1;
    // REFRESH (si nb de socket==-1 on manage les fenetres)
    int icn;
    icn = false;//IsIconic();
    QString lnk;

    if (mainWidget->SInfo.stat_back) {
        lnk.sprintf("%d/%d (+%d)", mainWidget->SInfo.lien_n, mainWidget->SInfo.lien_tot - 1, mainWidget->SInfo.stat_back);
    } else {
        lnk.sprintf("%d/%d", mainWidget->SInfo.lien_n, mainWidget->SInfo.lien_tot - 1);
    }

    // Iconmodus
    if (icn) {
        return;
    }

    int parsing = 0;

// qDebug() << "bb";
    if (!mainWidget->soft_term_requested) {
        if (!hts_setpause(mainWidget->global_opt, -1)) {
            if (!(parsing = hts_is_parsing(mainWidget->global_opt, -1))) {
                inforun->setText(translateString("Receiving files.."));
            } else {
                switch (hts_is_testing(mainWidget->global_opt)) {
                    case 0:
                        inforun->setText(translateString("Parsing HTML file.."));
                        break;
                    case 1:
                        inforun->setText(translateString("Parsing HTML file (testing links).."));
                        break;
                    case 2:
                        inforun->setText(translateString("Purging files.."));
                        break;
                    case 3:
                        inforun->setText(translateString("Loading cache in progress.."));
                        break;
                    case 4:
                        inforun->setText(translateString("Waiting for scheduled time.."));
                        break;
                    case 5:
                        inforun->setText(translateString("Transferring data.."));
                        break;
                }
            }
        } else {
            if (((toggle++) / 5) % 2) {
                inforun->setText(translateString("Paused (select [File]/[Pause transfer] to continue)"));
            } else {
                inforun->setText("");
            }
        }
    } else {
        if (((toggle++) / 5) % 2) {
            inforun->setText(translateString("Finishing pending transfers - Select [Cancel] to stop now!"));
        } else {
            inforun->setText("");
        }
    }

// qDebug() << "cc";
    if (mainWidget->SInfo.stat_time > 0) {
        i1->setText(QString::number(mainWidget->SInfo.stat_time));        // time
    } else {
        i1->setText(QString::number(mainWidget->SInfo.stat_time));          // time
    }

    i0->setText(QString::number(mainWidget->SInfo.stat_bytes));       // bytes

    i2->setText(lnk);    // scanned

    if (mainWidget->SInfo.stat_nsocket > 0) {
        i3->setText(QString::number(mainWidget->SInfo.stat_nsocket));          // socks
    } else {
        i3->setText("none");       // wait
    }

    QString st;

    st.sprintf("%d (%d)", mainWidget->SInfo.irate, mainWidget->SInfo.rate);

    i4->setText(st);    // rate

    i5->setText(QString::number(mainWidget->SInfo.stat_errors));

    i6->setText(QString::number(mainWidget->SInfo.stat_written));
//   qDebug() << "stat_time";
//
//         {
    QString tempo;
// qDebug() << "dd";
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

//         }
//   parsing = 0;
    /*if (!parsing) */
    {
//     if (true){
        int i;

//         qDebug() << "inProcessRefresh" << mainWidget->maxConnections;

        for (i = 0; i < mainWidget->maxConnections; i++) {
            if (mainWidget->StatsBuffer[i].sizetot > 0) {
                TStamp d = ((TStamp) mainWidget->StatsBuffer[i].size * 1000);
                d = d / ((TStamp) mainWidget->StatsBuffer[i].sizetot);
                mainWidget->StatsBuffer[i].offset = (int) d;
            } else {
                mainWidget->StatsBuffer[i].offset = 0;
            }
//             (*(QProgressBar*)tableWidget->cellWidget(i, 2)).setValue(mainWidget->StatsBuffer[i].offset);

//       QProgressBar *p = ( QProgressBar * ) tableWidget->cellWidget ( i, 2 );
//       p->setHidden ( !mainWidget->StatsBuffer[i].actived );
//       p->setValue ( mainWidget->StatsBuffer[i].offset );

            QString st;
            QLabel *ti;
            st = mainWidget->StatsBuffer[i].state; // state
            st.replace("&", "&&");
            ti = (QLabel*)tableWidget->cellWidget(i, 0);
            ti->setText(st);

            st = mainWidget->StatsBuffer[i].name; // name or file
            st.replace("&", "&&");
            ti = (QLabel*)tableWidget->cellWidget(i, 1);
            ti->setText(st);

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
//         QProgressBar *p = (QProgressBar *)tableWidget->cellWidget(0, 2);
// disconnect(p, SIGNAL(valueChanged(int)), this, SLOT(changeCollectionPane(QTreeWidgetItem*, int)));
// p->reset();
//     p->setValue (0);
        /*
                QLabel *ti;
                ti = (QLabel*)tableWidget->cellWidget(0, 0);
        //     qDebug() << "sca";
                ti->setText(translateString("scanning"));
                ti = (QLabel*)tableWidget->cellWidget(0, 1);

                ti->setText(mainWidget->StatsBuffer[0].name);*/

    }

// emit (toggleParse());
//   } // end of iconmodus
#if 0
    {
        static QString last_info = "";

        QString info;

        QTableWidgetItem * ti;

        if ((mainWidget->SInfo.stat_nsocket == -1)) {
            ti = tableWidget->item(0, 0);

            if (ti == NULL) {
                return;
            }

#if USE_RAS

            if (!has_started) {
#endif
                ti->setText(translateString("Waiting for specific hour to start"));

#if USE_RAS
                else {
                    ti->setText(translateString("Connecting to provider"));
                }

#endif
                QProgressBar *p = (QProgressBar *) tableWidget->cellWidget(1, 3);

                p->setRange(0, mainWidget->SInfo.ft);

                p->setValue(mainWidget->SInfo.ft - mainWidget->SInfo.stat_time);     // temps restant

                // SetDlgItemTextCP(inprogress, IDC_nm1,_SN(ft));
                if (icn /*&& ( !this_CSplitterFrame->iconifie )*/) {    // minimise mais pas en icone
                    info.sprintf("[%d s]", mainWidget->SInfo.stat_time);
                } else {
                    info =  translateString("Mirror waiting [%d seconds]");
                    info.replace("%d", QString::number(mainWidget->SInfo.stat_time));
                }
            } else {
                if (icn) {    // iconmodus
                    info.sprintf("[%s]", lnk);
                } else {
                    QString  byteb =  QString::number(mainWidget->SInfo.stat_bytes);
                    info = translateString("Site mirroring in progress [%s, %s bytes]");
                    info.replace("%s,", QString(lnk + ","));
                    info.replace("%s ", QString(byteb + " "));
                }
            }

            if (info != last_info) {   /* a change */
                last_info = info;
                mainWidget->setWindowTitle(last_info);
            }
        }

#endif
//       }

//     }

    }


#if 0

    void ProcessTab::htinfo_link_detected(char * chaine) {
        links->setText(chaine);
    }

    void ProcessTab::htinfo_mirror_info(char * chaine) {

        LabelProgress->setText(chaine);
    }

    void ProcessTab::htinfo_bytes_saved(char * chaine) {
        saved->setText(chaine);
    }

    void ProcessTab::htinfo_time(char * chaine) {
        time->setText(chaine);
        time->update();
    }

    void ProcessTab::htinfo_files_written(char * chaine) {
        written->setText(chaine);
    }

    void ProcessTab::htinfo_transfer_rate(char * chaine) {
        rate->setText(chaine);
    }

    void ProcessTab::htinfo_files_updated(char * chaine) {
        files->setText(chaine);
    }

    void ProcessTab::htinfo_active_connections(char * chaine) {
        TextLabel11->setText(chaine);
    }

    void ProcessTab::htinfo_errors(char * chaine) {
        errors->setText(chaine);
    }

    void ProcessTab::htinfo_state_url(char * chaine) {

        /*  if ( strcmp( chaine, listurl[0]) == 0)
          {
        */
        strcpy(listurl[0], chaine);
        url1->setText(listurl[0]);
        url2->setText(listurl[1]);
        url3->setText(listurl[2]);
        url4->setText(listurl[3]);
        url5->setText(listurl[4]);
        url6->setText(listurl[5]);
        url7->setText(listurl[6]);
        url8->setText(listurl[7]);


        strcpy(listurl[8], listurl[7]);
        strcpy(listurl[7], listurl[6]);
        strcpy(listurl[6], listurl[5]);
        strcpy(listurl[5], listurl[4]);
        strcpy(listurl[4], listurl[3]);
        strcpy(listurl[3], listurl[2]);
        strcpy(listurl[2], listurl[1]);
        strcpy(listurl[1], listurl[0]);

//  }

    }

    void ProcessTab::htinfo_state_url1(char * chaine) {
        url1->setText(chaine);
    }

    char* ProcessTab::htquestion1(void) {
        return Q1();
    }

    char* ProcessTab::htquestion2(void) {
        return Q2();
    }

    char* ProcessTab::htquestion3(void) {
        return Q3();
    }

    void ProcessTab::htcommandend(void) {
        endMirror();
    }

#endif

