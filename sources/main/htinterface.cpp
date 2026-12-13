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


#include "includes/httraqt.h"
#include "includes/ProgressTab.h"

#include <time.h>
#include <vector>

#ifdef __cplusplus
extern "C"
{
#endif

#include "includes/htinterface.h"


#include <httrack-library.h>
#include <htsglobal.h>
#include <htswrap.h>
#include <htsopt.h>
#include <htsdefines.h>


#ifdef __cplusplus
}
#endif


extern HTTraQt* mainWidget;

class MainWindow;


void __cdecl wrapper_init(t_hts_callbackarg * carg)
{
    //printf("Engine started\n");
    //   mirror_info("Engine started");
    wrapper_loop(NULL, NULL, NULL, 0, 0, 0, 0, 0, 0);
}


const char* __cdecl wrapper_query2(t_hts_callbackarg* carg, httrackp *opt, const char* question)
{
    // Called on the engine thread, and Qt widgets live on the GUI thread.
    const QString q = QString::fromUtf8(question);
    int ans = QMessageBox::No;

    QMetaObject::invokeMethod(mainWidget, [&q, &ans]() {
        ans = MessageBox::exec(NULL, cTranslator::translate(_QUEST), q, QMessageBox::Question);
    }, Qt::BlockingQueuedConnection);

    return ans == QMessageBox::Yes ? "Y" : "N";
}


int  __cdecl wrapper_end(t_hts_callbackarg* carg, httrackp *opt)
{
    htinfo_mirror_info((char*)cTranslator::translate(_ENDMIRROR).data());
    // qDebug() << "termine after htinfo_mirror_info";
    mainWidget->termine = 1;

    return 1;
}


void __cdecl htinfo_mirror_info(char *c)
{
    // status
}


// Fills a progress row's name, tooltip path and progress from a transfer.
static void fillStatsRow(t_StatsBuffer &row, const char *url_adr, const char *url_fil,
                         qint64 size, qint64 total, bool ready)
{
    QString s = strcmp(url_adr, "file://") ? QString(url_adr) : QString("localhost");

    if (url_fil[0] != '/') {
        s += "/";
    }

    s += url_fil;
    row.file = "";
    int pos = s.lastIndexOf('/');

    if (pos < 0) {
        return;
    }

    QString nm = s.mid(pos + 1);

    if (nm.length() == 0) {
        if (s != "/") {
            nm = s;
        } else {
            s = "";
        }
    }

    if (nm.length() > MAX_LEN_INPROGRESS) {
        nm = nm.left(16) + "..." + nm.right(16);
    }

    row.name = nm;
    row.file = s;

    if (total > 0) {
        row.sizeTotal = total;
        row.size = size;
    } else if (ready) {
        row.sizeTotal = size;
        row.size = size;
    } else {
        // Unknown length: show a bar that cycles every 8 KiB.
        row.sizeTotal = 8192;
        row.size = size % 8192;
    }
}


#ifndef HTTRACK_VERSION_NUMBER
// called each loop of HTTrack
int __cdecl wrapper_loop(t_hts_callbackarg* carg, httrackp *opt, lien_back* back, int back_max, int back_index, int lien_tot,  int lien_ntot, int stat_time, hts_stat_struct* stats)
{
    static TStamp prev_mytime = 0; /* ok */
    TStamp mytime;
    long int rate = 0;
    //     char st[256];
    //
    int stat_written = -1;
    int stat_updated = -1;
    int stat_errors = -1;
    int stat_warnings = -1;
    int stat_infos = -1;
    int nbk = -1;
    //     LLint nb = -1;
    int stat_nsocket = -1;
    LLint stat_bytes = -1;
    LLint stat_bytes_recv = -1;
    int irate = -1;


    // stats is NULL before the mirror starts.
    if (stats) {
        stat_written = stats->stat_files;
        stat_updated = stats->stat_updated_files;
        stat_errors = stats->stat_errors;
        stat_warnings = stats->stat_warnings;
        stat_infos = stats->stat_infos;
        nbk = stats->nbk;
        stat_nsocket = stats->stat_nsocket;
        irate = (int) stats->rate;
        //         nb = stats->nb;
        stat_bytes = stats->nb;
        stat_bytes_recv = stats->HTS_TOTAL_RECV;
    }

    //   if (!mainWidget->use_show)
    //         return 1;
    //   qDebug() << "max" << back_max << "index"<<  back_index;

    if (back_max == 0) {
        // en cas de manque de time
        mainWidget->SInfo.refresh = 1;//back_index;
        mainWidget->SInfo.stat_timestart = mtime_local();
        return 1;
    }

    if (mainWidget->termine || mainWidget->termine_requested) {
        mainWidget->SInfo.refresh = 0;    // pas de refresh
        mainWidget->termine_requested = 1;
        return 0;
    }

    if (stat_written >= 0) {
        mainWidget->SInfo.stat_written = stat_written;
    }

    if (stat_updated >= 0) {
        mainWidget->SInfo.stat_updated = stat_updated;
    }

    if (stat_errors >= 0) {
        mainWidget->SInfo.stat_errors = stat_errors;
    }

    if (stat_warnings >= 0) {
        mainWidget->SInfo.stat_warnings = stat_warnings;
    }

    if (stat_infos >= 0) {
        mainWidget->SInfo.stat_infos = stat_infos;
    }

    //     if (!mainWidget->SInfo.ask_refresh) {
    //         return 0;
    //     }

    // initialiser ft
    if (stat_nsocket == -1) {
        if (mainWidget->SInfo.ft == -1) {
            mainWidget->SInfo.ft = stat_time;
        }
    }

    mytime = mtime_local();

    if (stat_time < 0) {
        mainWidget->SInfo.stat_time = (int)(mytime - mainWidget->SInfo.stat_timestart);
    }

    if ((stat_time > 0) && (stat_bytes_recv > 0)) {
        rate = (int)(stat_bytes_recv / stat_time);
    } else {
        rate = 0;    // pas d'infos
    }

    /* Infos */
    if (stat_bytes >= 0) {
        mainWidget->SInfo.stat_bytes = stat_bytes;    // bytes
    }

    if (stat_time >= 0) {
        mainWidget->SInfo.stat_time = stat_time;    // time
    }

    if (lien_tot >= 0) {
        mainWidget->SInfo.lien_tot = lien_tot;    // nb liens
    }

    if (lien_ntot >= 0) {
        mainWidget->SInfo.lien_n = lien_ntot;    // scanned
    }

    mainWidget->SInfo.stat_nsocket = stat_nsocket;        // socks

    if (rate > 0) {
        mainWidget->SInfo.rate = rate;    // rate
    }

    if (irate >= 0) {
        mainWidget->SInfo.irate = irate;    // irate
    }

    if (mainWidget->SInfo.irate < 0) {
        mainWidget->SInfo.irate = mainWidget->SInfo.rate;
    }

    if (nbk >= 0) {
        mainWidget->SInfo.stat_back = nbk;
    }

    strc_int2bytes2 strc, strc2, strc3;

    if ((((mytime - prev_mytime) > 100) || ((mytime - prev_mytime) < 0))) {
        //         return (mainWidget->termine == 0);
        //     }

        prev_mytime = mytime;

        //     st[0] = '\0';
        //
        //     qsec2str(st, stat_time);
        mainWidget->mutex.lock();

        // parcourir registre des liens
        if (back_index >= 0) {    // seulement si index pass�
            //             mainWidget->SInfo.refresh = 1; // ???
            //             return (mainWidget->termine == 0);
            //         }

            //     mainWidget->clearStatsBuffer();

            int index = 0;
            //   bool ok = false;       // idem

            // becouse we write into mainWidget->StatsBuffer


            mainWidget->clearStatsBuffer();

            // back_index is number of "Sockets", also max number of rows in the progressbar for displaying
            for (int k = 0; k < 2; k++) {   // 0: aktuelle verbindung 1: andere verbindungen
                for (int j = 0; (j < 3) && (index < NStatsBuffer); j++) {       // durchgang der priorität
                    int max = 1;

                    if ((back_max * k) > max) {
                        max = back_max * k;
                    }

                    for (int _i = 0 + k; (_i < max) && (index < NStatsBuffer); _i++) { // nummer der verbindung
                        int i = (back_index + _i) % back_max;    // anfang vom "ersten"

                        if (back[i].status < 0) {    // signifie "lien actif"
                            continue;
                        }

                        // if (strlen(back[i].url_fil) > 0){
                        //     qDebug() << "status " << (int)back[i].status << " name " << back[i].url_fil << " i=" << i << endl;
                        // }
                        bool ok = false;

                        switch (j) {
                            case 0:  {   // prioritaire
                                if ((back[i].status > 0) && (back[i].status < 99)) {
                                    mainWidget->StatsBuffer[index].strStatus = cTranslator::translate(_RECEIVE);
                                    ok = true;
                                }

                                break;
                            }

                            case 1: {
                                switch (back[i].status) {
                                    case STATUS_WAIT_HEADERS: { // 99
                                        mainWidget->StatsBuffer[index].strStatus = cTranslator::translate(_REQUEST);
                                        ok = true;
                                        break;
                                    }

                                    case STATUS_CONNECTING: {  // 100
                                        mainWidget->StatsBuffer[index].strStatus = cTranslator::translate(_CONNECT);
                                        ok = true;
                                        break;
                                    }

                                    case STATUS_WAIT_DNS: {  // 101
                                        mainWidget->StatsBuffer[index].strStatus = cTranslator::translate(_SEARCH);
                                        ok = true;
                                        break;
                                    }

                                    case STATUS_FTP_TRANSFER: {   // 1000
                                        mainWidget->StatsBuffer[index].strStatus = QString("ftp: %1").arg(back[i].info);
                                        ok = true;
                                        break;
                                    }

                                    case STATUS_SSL_WAIT_HANDSHAKE: {       // 102
                                        mainWidget->StatsBuffer[index].strStatus = cTranslator::translate(_CONNECT);
                                        ok = true;
                                        break;
                                    }

                                    case STATUS_ALIVE: {       // waiting (keep-alive)
                                        mainWidget->StatsBuffer[index].strStatus = cTranslator::translate(_WAITING);
                                        ok = true;
                                        break;
                                    }

                                    default:
                                        //qDebug() << "1 status" << back[i].status  <<  back[i].url_fil;
                                        break;
                                }

                                break;
                            }

                            default: {
                                if (back[i].status == STATUS_READY) {    // STATUS_READY
                                    if ((back[i].r.statuscode == HTTP_OK)) {
                                        mainWidget->StatsBuffer[index].strStatus = cTranslator::translate(_READY);
                                        ok = true;
                                    } else if ((back[i].r.statuscode >= 100) && (back[i].r.statuscode <= 599)) {
                                        char tempo[256];
                                        tempo[0] = '\0';
                                        infostatuscode(tempo, back[i].r.statuscode);
                                        mainWidget->StatsBuffer[index].strStatus = tempo;
                                        ok = true;
                                    } else {
                                        //                                         mainWidget->StatsBuffer[index].strStatus = cTranslator::translate(_ERROR);
                                        //                                                                                 ok = true;
                                    }
                                }

                                break;
                            }
                        }

                        if (ok) {
                            t_StatsBuffer &row = mainWidget->StatsBuffer[index];
                            row.back = i;
                            row.url_sav = back[i].url_sav;
                            fillStatsRow(row, back[i].url_adr, back[i].url_fil, back[i].r.size,
                                         back[i].r.totalsize, back[i].status == STATUS_READY);
                            index++;
                        }
                    }
                }
            }
        }

        mainWidget->mutex.unlock();

#ifdef MY_DEBUG

        for (int d = 0; d < index; d++) {
            if (mainWidget->StatsBuffer[d].strStatus.length() > 0) {
                qDebug() << "index=" << d <<  mainWidget->StatsBuffer[d].file <<  mainWidget->StatsBuffer[d].size;
            }
        }

#endif
        //     ((ProgressTab*)mainWidget->widgets[4])->inProcessRefresh();
        //     qDebug() << "index = " << index;


        mainWidget->SInfo.refresh = 1;
    }

    return (mainWidget->termine == 0);
}

#else

// The GUI thread reads progress through pollEngine(), so the hook only answers "go on?".
int __cdecl wrapper_loop(t_hts_callbackarg* carg, httrackp *opt, lien_back* back, int back_max, int back_index, int lien_tot,  int lien_ntot, int stat_time, hts_stat_struct* stats)
{
    if (mainWidget->termine || mainWidget->termine_requested) {
        mainWidget->termine_requested = 1;
        return 0;
    }

    return 1;
}


// Status label of a transfer, or an empty string to leave the row out.
static QString transferStatus(const hts_transfer &t)
{
    switch (t.state) {
        case HTS_TRANSFER_RECEIVE:
            return cTranslator::translate(_RECEIVE);

        case HTS_TRANSFER_REQUEST:
            return cTranslator::translate(_REQUEST);

        case HTS_TRANSFER_CONNECTING:
        case HTS_TRANSFER_TLS:
            return cTranslator::translate(_CONNECT);

        case HTS_TRANSFER_DNS:
            return cTranslator::translate(_SEARCH);

        case HTS_TRANSFER_FTP:
            return QString("ftp: %1").arg(t.info);

        case HTS_TRANSFER_KEEPALIVE:
            return cTranslator::translate(_WAITING);

        case HTS_TRANSFER_DONE: {
            if (t.statuscode == HTTP_OK) {
                return cTranslator::translate(_READY);
            }

            if (t.statuscode >= 100 && t.statuscode <= 599) {
                char tempo[256];
                tempo[0] = '\0';
                infostatuscode(tempo, t.statuscode);
                return tempo;
            }

            return QString();
        }

        default:
            return QString();
    }
}


// Display order: receiving first, then setting up, then finished.
static int transferRank(hts_transfer_state state)
{
    switch (state) {
        case HTS_TRANSFER_RECEIVE:
            return 0;

        case HTS_TRANSFER_DONE:
            return 2;

        default:
            return 1;
    }
}


void pollEngine()
{
    httrackp *opt = mainWidget->global_opt;
    hts_mirror_stats ms;

    if (opt == NULL || HTS_GET_STATS_COPY(opt, &ms) != 1) {
        return;
    }

    const hts_stat_struct &st = ms.stat;
    t_InpInfo &info = mainWidget->SInfo;
    int stat_time = st.stat_timestart > 0 ? (int)(time(NULL) - st.stat_timestart) : 0;

    info.stat_written = st.stat_files;
    info.stat_updated = st.stat_updated_files;
    info.stat_errors = st.stat_errors;
    info.stat_warnings = st.stat_warnings;
    info.stat_infos = st.stat_infos;
    info.stat_back = st.nbk;
    info.stat_nsocket = st.stat_nsocket;
    info.stat_bytes = st.nb;
    info.stat_time = stat_time;
    info.lien_tot = ms.lien_tot;
    info.lien_n = ms.lien_n;
    info.irate = (int) st.rate;

    if (stat_time > 0 && st.HTS_TOTAL_RECV > 0) {
        info.rate = (int)(st.HTS_TOTAL_RECV / stat_time);
    }

    // The first call only turns the copy on, and the count may grow between the two calls.
    static std::vector<hts_transfer> rows;
    int n = HTS_GET_TRANSFERS(opt, (hts_transfer *) NULL, 0);

    if (n > 0) {
        rows.resize(n);
        n = HTS_GET_TRANSFERS(opt, rows.data(), rows.size());
        n = qMin(n, (int) rows.size());
    }

    mainWidget->clearStatsBuffer();
    int index = 0;

    // The slot the engine waits on comes first, as the old back[] walk did.
    for (int current = 1; current >= 0; current--) {
        for (int rank = 0; rank < 3; rank++) {
            for (int r = 0; r < n && index < NStatsBuffer; r++) {
                const hts_transfer &t = rows[r];

                if ((t.current ? 1 : 0) != current || transferRank(t.state) != rank) {
                    continue;
                }

                QString status = transferStatus(t);

                if (status.isEmpty()) {
                    continue;
                }

                t_StatsBuffer &row = mainWidget->StatsBuffer[index];
                row.strStatus = status;
                row.back = t.slot;
                row.slot = t.slot;
                row.id = t.id;
                row.url_sav = t.url_sav;
                fillStatsRow(row, t.url_adr, t.url_fil, t.size_done, t.size_total,
                             t.state == HTS_TRANSFER_DONE);
                index++;
            }
        }
    }

    info.refresh = 1;
}

#endif


#ifndef HTTRACK_VERSION_NUMBER
char* next_token(char* p, int flag)
{
    int detect = 0;
    int quote = 0;
    p--;

    do {
        p++;

        if (flag && (*p == '\\')) { // sauter \x ou \"
            if (quote) {
                char c = '\0';

                if (*(p + 1) == '\\') {
                    c = '\\';
                } else if (*(p + 1) == '"') {
                    c = '"';
                }

                if (c) {
                    char* tempo = (char*)malloc(strlen(p) + 2 + 2);
                    tempo[0] = c;
                    tempo[1] = '\0';
                    strcat(tempo, p + 2);
                    strcpy(p, tempo);
                    free(tempo);
                }
            }
        } else if (*p == 34) { // guillemets (de fin)
            char* tempo = (char*)malloc(strlen(p) + 2);
            tempo[0] = '\0';
            strcat(tempo, p + 1);
            strcpy(p, tempo);  /* wipe "" */
            p--;
            /* */
            quote = !quote;
            /* */
            free(tempo);
        } else if (*p == 32) {
            if (!quote) {
                detect = 1;
            }
        } else if (*p == '\0') {
            p = NULL;
            detect = 1;
        }
    } while (!detect);

    return p;
}
#endif


void httraq_main()
{
    int r; // result

    mainWidget->termine = 0;
    mainWidget->termine_requested = 0;
    mainWidget->shell_terminated = 0;
    mainWidget->soft_term_requested = 0;

    {
        CHAIN_FUNCTION(mainWidget->global_opt, init, wrapper_init, NULL);
        CHAIN_FUNCTION(mainWidget->global_opt, end,  wrapper_end, NULL);
        CHAIN_FUNCTION(mainWidget->global_opt, query2, wrapper_query2, NULL);
        CHAIN_FUNCTION(mainWidget->global_opt, loop,  wrapper_loop, NULL);

        string cmdPar = mainWidget->cmdOpt.toStdString();
#ifdef HTTRACK_VERSION_NUMBER
        int argc = 0;
        char **argv = hts_split_command("httraqt", cmdPar.c_str(), &argc);

        if (argv != NULL) {
            r = hts_main2(argc, argv, mainWidget->global_opt);
            hts_free(argv);

            // threadFinished() frees the opt, so the engine's FTP workers must be gone first.
            while (!hts_wait_stopped(mainWidget->global_opt, 1000)) {
            }
        }
#else
        char **argv;
        int argvAlloc = 1024;
        int argc = 1;
        {
            char* p = (char*)cmdPar.c_str();
            argv = (char**) malloc(argvAlloc * sizeof(char*));
            argv[0] = (char*)"httraqt";

            do {
                if (argc >= argvAlloc) {
                    argvAlloc *= 2;
                    argv = (char**) realloc(argv, argvAlloc * sizeof(char*));

                    if (argv == NULL) {
                        break;
                    }
                }

                argv[argc++] = p;
                argv[argc] = NULL;

                p = next_token(p, 0); // prochain token

                if (p) {
                    *p = 0;  // octet nul (tableau)
                    p++;
                }
            } while (p != NULL);
        }

        r = hts_main2(argc, argv, mainWidget->global_opt);

        sleep(1);
        free(argv);
#endif
    }
    mainWidget->termine = 1;
}

