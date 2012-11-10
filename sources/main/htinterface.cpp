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
/*
#include <stdio.h>
#include <stdlib.h>
#include <string.h>*/

#include "./includes/httraq.h"
#include "./includes/ProcessTab.h"




#ifdef __cplusplus
extern "C"
{
#endif

    int termine=0;
    int termine_requested=0;
    int shell_terminated=0;
    int soft_term_requested=0;

#include "./includes/htinterface.h"

#include <httrack-library.h>
#include <htsglobal.h>
#include <htswrap.h>
#include <htsopt.h>
#include <htsdefines.h>

// #include <htsdefines.h>

#ifdef __cplusplus
}

#endif

class ProcessTab;



// #include "./includes/httraq.h"


extern HTTraQt* mainWidget;

class MainWindow;

static void wrapper_init()
{
    //printf("Engine started\n");
//   mirror_info("Engine started");
#ifdef _WIN32
    {
        WORD   wVersionRequested;   // requested version WinSock API
        WSADATA wsadata;            // Windows Sockets API data
        int stat;
        wVersionRequested = 0x0101;
        stat = WSAStartup(wVersionRequested, &wsadata);

        if (stat != 0) {
            printf("Winsock not found!\n");
            return;

        } else

            if (LOBYTE(wsadata.wVersion) != 1  && HIBYTE(wsadata.wVersion) != 1) {
                printf("WINSOCK.DLL does not support version 1.1\n");
                WSACleanup();
                return;
            }
    }

#endif
    wrapper_loop(NULL, NULL, NULL, 0, 0, 0, 0, NULL, 0);
}


void htinfo_mirror_info(char *c)
{
    // status
}

/*
void httraq::htcommandend ( void ) {
//   kMirrorViewGlobal->endMirror();
}*/

int scan_end(void)
{
    mainWidget->activatePage(5);
}


/*int   (* t_hts_htmlcheck_loop)(t_hts_callbackarg *carg, httrackp *opt,
                                       lien_back* back, int back_max, int back_index,
                                       int lien_tot, int lien_ntot,
                                       int stat_time, hts_stat_struct* stats); {*/
int  wrapper_loop(void *carg, httrackp *opt, lien_back* back, int back_max, int back_index, int lien_tot,  int lien_ntot, int stat_time, hts_stat_struct* stats)      // appel� � chaque boucle de HTTrack
{
    static TStamp prev_mytime = 0; /* ok */
//     static t_InpInfo SInfo;
    //     static t_InpInfo mainWidget->SInfo; /* ok */
    //
    TStamp mytime;
    long int rate = 0;
    char st[256];
    char chaine_cat[512];
    //
    int stat_written = -1;
    int stat_updated = -1;
    int stat_errors = -1;
    int stat_warnings = -1;
    int stat_infos = -1;
    int nbk = -1;
    LLint nb = -1;
    int stat_nsocket = -1;
    LLint stat_bytes = -1;
    LLint stat_bytes_recv = -1;
    int irate = -1;

    mainWidget->mutex.lock();

//   lien_back* back = (lien_back*)&_back;
// qDebug() << "loop";
// return 1;
//     ASSERT(stats)
//     IsBadReadPtr(stats, sizeof(hts_stat_struct));

    if (stats) {
        stat_written = stats->stat_files;
        stat_updated = stats->stat_updated_files;
        stat_errors = stats->stat_errors;
        stat_warnings = stats->stat_warnings;
        stat_infos = stats->stat_infos;
        nbk = stats->nbk;
        stat_nsocket = stats->stat_nsocket;
        irate = (int) stats->rate;
        nb = stats->nb;
        stat_bytes = stats->nb;
        stat_bytes_recv = stats->HTS_TOTAL_RECV;
    }

//   if (!mainWidget->use_show)
//         return 1;
//   qDebug() << "max" << back_max << "index"<<  back_index;

    if (back_max == 0) {
#if !SHELL_MULTITHREAD
//     last_time=0;
#endif
        // en cas de manque de time
        mainWidget->SInfo.refresh = 1;
        mainWidget->SInfo.stat_timestart = mtime_local();
        mainWidget->mutex.unlock();
        return 1;
    }


    if ((termine) || (termine_requested)) {
        mainWidget->SInfo.refresh=0;      // pas de refresh
//     mainWidget->SInfo.refresh=0;      // pas de refresh
        termine_requested=1;
        mainWidget->mutex.unlock();
//     WHTT_UNLOCK();
        return 0;
    }

    if (stat_written>=0) mainWidget->SInfo.stat_written=stat_written;
    if (stat_updated>=0) mainWidget->SInfo.stat_updated=stat_updated;
    if (stat_errors>=0)  mainWidget->SInfo.stat_errors=stat_errors;
    if (stat_warnings>=0)  mainWidget->SInfo.stat_warnings=stat_warnings;
    if (stat_infos>=0)  mainWidget->SInfo.stat_infos=stat_infos;


    if (!mainWidget->SInfo.ask_refresh) {
        mainWidget->mutex.unlock();
        return 0;
    }


//     mainWidget->SInfo.ask_refresh=0;

    // initialiser ft
    if ((stat_nsocket==-1)) {
        if (mainWidget->SInfo.ft==-1) {
            mainWidget->SInfo.ft=stat_time;
        }
    }

    mytime = mtime_local();

    if (stat_time<0) mainWidget->SInfo.stat_time=(int)(mytime-mainWidget->SInfo.stat_timestart);

    if ((stat_time > 0) && (stat_bytes_recv > 0)) {
        rate = (int)(stat_bytes_recv / stat_time);
    } else {
        rate = 0;    // pas d'infos
    }

    /* Infos */
    if (stat_bytes >= 0) mainWidget->SInfo.stat_bytes = stat_bytes;    // bytes
    if (stat_time >= 0) mainWidget->SInfo.stat_time = stat_time;    // time
    if (lien_tot >= 0) mainWidget->SInfo.lien_tot = lien_tot;    // nb liens
    if (lien_ntot >= 0) mainWidget->SInfo.lien_n = lien_ntot;    // scanned

    mainWidget->SInfo.stat_nsocket = stat_nsocket;        // socks

    if (rate > 0) mainWidget->SInfo.rate = rate;    // rate
    if (irate >= 0) mainWidget->SInfo.irate = irate;    // irate
    if (mainWidget->SInfo.irate < 0) mainWidget->SInfo.irate = mainWidget->SInfo.rate;
    if (nbk >= 0) mainWidget->SInfo.stat_back = nbk;
    if (stat_written >= 0) mainWidget->SInfo.stat_written = stat_written;
    if (stat_updated >= 0) mainWidget->SInfo.stat_updated = stat_updated;
    if (stat_errors >= 0) mainWidget->SInfo.stat_errors = stat_errors;
    if (stat_warnings >= 0) mainWidget->SInfo.stat_warnings = stat_warnings;
    if (stat_infos >= 0) mainWidget->SInfo.stat_infos = stat_infos;

    strc_int2bytes2 strc, strc2, strc3;

    prev_mytime = mytime;

    st[0] = '\0';

    qsec2str(st, stat_time);

    // parcourir registre des liens
    if (back_index < 0) {    // seulement si index pass�
//     qDebug() << (int)back_index;

        mainWidget->mutex.unlock();
        return (mainWidget->termine == 0);
    }

//        int j,k;
//         int index=0;
//         int ok=0;         // idem
//         int l;            // idem
    int M=32;         // idem
//   qDebug() << "init";

    for (int i = 0; i < NStatsBuffer; i++) {
        mainWidget->StatsBuffer[i].state = ""; // etat
        mainWidget->StatsBuffer[i].name = "";  // nom
        mainWidget->StatsBuffer[i].file = "";  // fichier
        mainWidget->StatsBuffer[i].url_sav = "";
        mainWidget->StatsBuffer[i].back = 0;
        mainWidget->StatsBuffer[i].size = 0;
        mainWidget->StatsBuffer[i].sizetot = 0;
    }

    int index = 0;

    bool ok = false;       // idem
//   StatsBufferback=(void*) back;
//         StatsBufferback_max=back_max;

    for (int k = 0; k < 2; k++) {   // 0: lien en cours 1: autres liens
        for (int j = 0; (j < 3) && (index < NStatsBuffer); j++) {       // passe de priorit�
//       int _i;
            int max = 1;

            if ((back_max * k) > max) {
                max = back_max * k;
            }

            for (int _i = 0 + k; (_i < max) && (index < NStatsBuffer); _i++) {       // no lien
                int i = (back_index + _i) % back_max;    // commencer par le "premier" (l'actuel)
//         qDebug() << "a-a";
//         if (i > NSTATSBUFFER) // not much than buffer max size
//           break;

//         qDebug() << "back_max=" << back_max << " i=" << i << " back_index=" << back_index << " _i=" << _i << " max=" << max << " index=" << index;

                if (back[i].status < 0) {    // signifie "lien actif"
//           qDebug() << "continue";
                    continue;
                }

                // int ok=0;  // OPTI
                ok = false;

                switch (j) {
                    case 0:     // prioritaire
                        if ((back[i].status > 0) && (back[i].status < 99)) {
                            mainWidget->StatsBuffer[index].state = translateString("receive");
                            ok = true;
                        }

                        break;

                    case 1:
                        if (back[i].status == STATUS_WAIT_HEADERS) {  // 99
                            mainWidget->StatsBuffer[index].state = translateString("request");
                            ok = true;
                            break;
                        }

                        if (back[i].status == STATUS_CONNECTING) {  // 100
                            mainWidget->StatsBuffer[index].state = translateString("connect");
                            ok = true;
                            break;
                        }

                        if (back[i].status == STATUS_WAIT_DNS) {  // 101
                            mainWidget->StatsBuffer[index].state = translateString("search");
                            ok = true;
                            break;
                        }

                        if (back[i].status == STATUS_FTP_TRANSFER) {   // 1000
                            mainWidget->StatsBuffer[index].state = QString("ftp: %1").arg(back[i].info);
                            ok = true;
                            break;
                        }

                        if (back[i].status == STATUS_SSL_WAIT_HANDSHAKE) {       // 102
                            mainWidget->StatsBuffer[index].state = translateString("connect");
                            ok = true;
                            break;
                        }

                        if (back[i].status == STATUS_ALIVE) {       // waiting (keep-alive)
                            mainWidget->StatsBuffer[index].state = translateString("waiting");
                            ok = true;
                        }

                        break;

                    default:
                        if (back[i].status == STATUS_READY) {    // 0
                            if ((back[i].r.statuscode == 200)) {
                                mainWidget->StatsBuffer[index].state = translateString("ready");
                                ok = true;
                                break;
                            }

                            if ((back[i].r.statuscode >= 100) && (back[i].r.statuscode <= 599)) {
                                char tempo[256];
                                tempo[0] = '\0';
                                infostatuscode(tempo, back[i].r.statuscode);
                                mainWidget->StatsBuffer[index].state = tempo;
                                ok = true;
                                break;
                            } else {
                                mainWidget->StatsBuffer[index].state = translateString("error");
                                ok = true;
                            }
                        }

                        break;
                }

//         qDebug() << "j=" << j;

                if (ok) {
//                                 char BIGSTK s[HTS_URLMAXSIZE*2];
                    //
                    mainWidget->StatsBuffer[index].back = i;      // index pour + d'infos
                    //
//                                 s[0]='\0';
                    QString s;
                    mainWidget->StatsBuffer[index].url_sav = back[i].url_sav; // pour cancel

                    if (strcmp(back[i].url_adr, "file://")) {
                        s += back[i].url_adr;
                    } else {
                        s += "localhost";
                    }

                    if (back[i].url_fil[0] != '/') {
                        s += "/";
                    }

//                                     strcatbuff(s,"/");
                    s += back[i].url_fil;

                    mainWidget->StatsBuffer[index].file = "";
                    int pos;
                    pos = s.lastIndexOf('/');
                    if (pos>=0) {
                        mainWidget->StatsBuffer[index].name = s.mid(pos+1);

                    }

                    mainWidget->StatsBuffer[index].file = s;

                    if (back[i].r.totalsize > 0) {    // taille prédéfinie
                        mainWidget->StatsBuffer[index].sizetot = back[i].r.totalsize;
                        mainWidget->StatsBuffer[index].size = back[i].r.size;

                    } else { // pas de taille prédéfinie
                        if (back[i].status == STATUS_READY) {    // prêt
                            mainWidget->StatsBuffer[index].sizetot = back[i].r.size;
                            mainWidget->StatsBuffer[index].size = back[i].r.size;

                        } else {
                            mainWidget->StatsBuffer[index].sizetot = 8192;
                            mainWidget->StatsBuffer[index].size = (back[i].r.size % 8192);
                        }
                    }

                    index++;
                }

//         qDebug() << "2";
            }
        }
    }
//   }
// qDebug() << "process";

    mainWidget->SInfo.refresh=1;

    (*(ProcessTab*)mainWidget->widgets[4]).inProcessRefresh();

    mainWidget->mutex.unlock();

    return (mainWidget->termine == 0);
}

char* wrapper_query(void *carg, httrackp *opt, char* question)
{
//char* __cdecl htsshow_query(char* question) {
//  static char s[12]="";
    int res;
    QString q = QString("%1Press <Y><Enter> to confirm, <N><Enter> to abort").arg(question);
    res = QMessageBox::question(NULL, "Question", q);
    return (char*)"N";
}

char* wrapper_query2(void *carg, httrackp *opt,  char* question)
{
//char* __cdecl htsshow_query(char* question) {
//  static char s[12]="";
    int res;
    QString q = QString("%1Press <Y><Enter> to confirm, <N><Enter> to abort").arg(question);
    res = QMessageBox::question(NULL, "Question", q);
    return (char*)"N";
}

char* wrapper_query3(void *carg, httrackp *opt,  char* question)
{
//char* __cdecl htsshow_query(char* question) {
//  static char s[12]="";
    int res;
    QString q = QString("%1Press <Y><Enter> to confirm, <N><Enter> to abort").arg(question);
    res = QMessageBox::question(NULL, "Question", q);
    return (char*)"N";
}

int wrapper_check(void *carg, httrackp *opt, char* adr, char* fil, int status)
{
    /* testprgm** printf("Link status tested: http://%s%s\n",adr,fil);
    mirror_testc("Link status tested"); */
    return -1;
}

int wrapper_check_mime(void *carg, httrackp *opt, const char* adr,const char* fil,const char* mime,int status)    // appelé par le wizard
{
//     ATLTRACE(__FUNCTION__ " : check %s%s : <%s>\r\n", adr, fil, mime);
    return -1;
}

void wrapper_pause(void *carg, httrackp *opt, char* lockfile)
{
//void __cdecl htsshow_pause(char* lockfile) {
    while (QFile::exists(lockfile)) {
        sleep(1000);
    }

}


char* next_token(char* p,int flag)
{
    int detect=0;
    int quote=0;
    p--;
    do {
        p++;
        if (flag && (*p=='\\')) {   // sauter \x ou \"
            if (quote) {
                char c='\0';
                if (*(p+1)=='\\') {
                    c='\\';
                } else if (*(p+1)=='"') {
                    c='"';
                }

                if (c) {
                    char* tempo = (char*)malloc(strlen(p) + 2 + 2);
                    tempo[0]=c;
                    tempo[1]='\0';
                    strcat(tempo,p+2);
                    strcpy(p,tempo);
                    free(tempo);
                }
            }
        } else if (*p==34) { // guillemets (de fin)
            char* tempo = (char*)malloc(strlen(p) + 2);
            tempo[0]='\0';
            strcat(tempo,p+1);
            strcpy(p,tempo);   /* wipe "" */
            p--;
            /* */
            quote=!quote;
            /* */
            free(tempo);
        } else if (*p==32) {
            if (!quote) {
                detect=1;
            }
        } else if (*p=='\0') {
            p=NULL;
            detect=1;
        }
    } while (!detect);
    return p;
}


void httraq_main()
{
//     char* argv[]      = {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL};
//     int         argc = 0;

    hts_init();
//   qDebug() << "launch";
    mainWidget->global_opt = hts_create_opt();
#if 1
    htswrap_add(mainWidget->global_opt, "init", (void*)wrapper_init);
    htswrap_add(mainWidget->global_opt, "uninit", (void*) wrapper_uninit);
    htswrap_add(mainWidget->global_opt, "start", (void*) wrapper_start);
    htswrap_add(mainWidget->global_opt, "end", (void*) wrapper_end);
    htswrap_add(mainWidget->global_opt, "chopt", (void*) wrapper_chopt);
    htswrap_add(mainWidget->global_opt, "preprocess", (void*)wrapper_preprocesshtml);
    htswrap_add(mainWidget->global_opt, "postprocess", (void*)wrapper_postprocesshtml);
    htswrap_add(mainWidget->global_opt, "check_html", (void*) wrapper_checkhtml);
    htswrap_add(mainWidget->global_opt, "query",(void*)wrapper_query);
    htswrap_add(mainWidget->global_opt, "query2",(void*)wrapper_query2);
    htswrap_add(mainWidget->global_opt, "query3",(void*)wrapper_query3);
    htswrap_add(mainWidget->global_opt, "loop", (void*) wrapper_loop);
    htswrap_add(mainWidget->global_opt, "check_link", (void*) wrapper_check);
    htswrap_add(mainWidget->global_opt, "check_mime", (void*)wrapper_check_mime);
    htswrap_add(mainWidget->global_opt, "pause", (void*) wrapper_pause);
    htswrap_add(mainWidget->global_opt, "filesave", (void*) wrapper_filesave);
    htswrap_add(mainWidget->global_opt, "filesave2", (void*) wrapper_filesave2);
//     htswrap_add(mainWidget->global_opt, "link-detected", (void*) wrapper_linkdetected);
//     htswrap_add(mainWidget->global_opt, "transfer-status", (void*) wrapper_xfrstatus);
#else
    CHAIN_FUNCTION(mainWidget->global_opt, init, wrapper_init, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, uninit, wrapper_uninit, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, start, wrapper_start, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, end, wrapper_end, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, chopt, wrapper_chopt, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, preprocess, wrapper_preprocesshtml, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, postprocess, wrapper_postprocesshtml, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, check_html, wrapper_checkhtml, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, query, wrapper_query, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, query2, wrapper_query2, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, query3, wrapper_query3, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, loop, wrapper_loop, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, check_link, wrapper_check, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, check_mime, wrapper_check_mime, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, pause, wrapper_pause, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, filesave, wrapper_filesave, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, filesave2, wrapper_filesave2, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, linkdetected, wrapper_linkdetected, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, linkdetected2, wrapper_linkdetected2, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, xfrstatus, wrapper_xfrstatus, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, savename, wrapper_savename, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, sendhead, wrapper_sendheader, NULL);
    CHAIN_FUNCTION(mainWidget->global_opt, receivehead, wrapper_receiveheader, NULL);
#endif
//     mainWidget->lst = mainWidget->cmdOpt.split(" "); // das hier ist falsch!
    string cmdPar = mainWidget->cmdOpt.toAscii().data();
    qDebug() << mainWidget->cmdOpt;
//   char _argv[][256];// = {"httraqt" , "http://www.heise.de" , "-r2" , "+*" , ""  };
//   char* argv[256];//      = {NULL           , NULL    , NULL  , NULL        , NULL};
#if 0
    int i;
//   int argc = 0;
//   httrackp *opt;
//   int ret;
    mainWidget->argc = 1;
    mainWidget->argv[mainWidget->argc++] = (char*)"httraqt";

    for (i = 0; i < mainWidget->lst.size(); ++i) {
        if (mainWidget->lst.at(i).length() == 0) {
            continue;
        }

        qDebug() << mainWidget->lst.at(i) << mainWidget->argc;

        mainWidget->argv[mainWidget->argc++] = (char*) mainWidget->lst.at(i).toLatin1().data();

        mainWidget->argv[mainWidget->argc] = NULL;
    }
#endif
// couper en morceaux
    char **argv;
    int argvAlloc = 1024;
    int argc=1;
    {
        char* p=(char*)cmdPar.c_str();
        argv = (char**) malloc(argvAlloc * sizeof(char*));
        argv[0]="httraqt";
        do {
            if (argc >= argvAlloc) {
                argvAlloc *= 2;
                argv = (char**) realloc(argv, argvAlloc * sizeof(char*));
                if (argv == NULL) break;
            }
//             qDebug() << p << argc;
            argv[argc++]=p;
            argv[argc]= NULL;

            p=next_token(p,0);    // prochain token
            if (p) {
                *p=0;    // octet nul (tableau)
                p++;
            }
        } while (p!=NULL);
    }

    int r = hts_main2(argc, argv, mainWidget->global_opt);
//     int r = hts_main(argc, argv);

//     qDebug() << i << mainWidget->argc;

    hts_free_opt(mainWidget->global_opt);
    hts_uninit();

    qDebug() << "deb" << r;

}

void wrapper_filesave(void *carg, httrackp *opt, char* file)
{
}

void wrapper_filesave2(void *carg, httrackp *opt, const char* adr, const char* fil, const char* save, int is_new, int is_modified, int not_updated)
{
//     ATLTRACE(__FUNCTION__ " : saving %s%s as %s (new=%d, modified=%d, notupdated=%d)\r\n", adr, fil, save, is_new, is_modified, not_updated);
}

int wrapper_linkdetected(void* c, char* link)
{
    return 1;
}

int wrapper_linkdetected2(t_hts_callbackarg *carg, httrackp *opt,  char* link, const char* start_tag)
{
    return 1;
}
static int wrapper_receiveheader(void *carg, httrackp *opt,  char* buff, const char* adr, const char* fil, const char* referer_adr, const char* referer_fil, htsblk* incoming)
{
    return 1;
}

static int wrapper_xfrstatus(void *carg, httrackp *opt, void* back)
{
    return 1;
}

int wrapper_savename(void* c, char* adr_complete, char* fil_complete, char* referer_adr, char* referer_fil, char* save)
{
    return 1;
}


void wrapper_uninit(void *carg)
{
    //printf("Engine exited\n");
    htinfo_mirror_info((char*)"Engine exited");
    scan_end();
//   htcommandend();
#ifdef _WIN32
    WSACleanup();
#endif
}

//
int wrapper_start(void *carg, httrackp *opt)
{
    htinfo_mirror_info((char*)"Started");

//   use_show=0;

    if (mainWidget->global_opt->verbosedisplay == 2) {
//     use_show=1;
        //einbauen status display crear
        // vt_clear();
    }

    return 1;
}

int wrapper_chopt(void *carg, httrackp *opt)
{
    return wrapper_start(carg, opt);
}

int wrapper_preprocesshtml(void *carg, httrackp *opt, char** html,int* len,const char* url_address,const char* url_file)
{
//     ATLTRACE(__FUNCTION__ " : preprocessing %s%s (%d bytes)\r\n", url_address, url_file, *len);
    return 1;
}
int wrapper_postprocesshtml(void *carg, httrackp *opt, char** html,int* len,const char* url_address,const char* url_file)
{
//     ATLTRACE(__FUNCTION__ " : postprocessing %s%s (%d bytes)\r\n", url_address, url_file, *len);
    //char *old = *html;
    //*html = hts_strdup(*html);
    //hts_free(old);
    return 1;
}

int  wrapper_end(void *carg, httrackp *opt)
{
    htinfo_mirror_info((char*)"End of mirror");
    return 1;
}

int wrapper_checkhtml(void *carg, httrackp *opt, char* html, int len, char* url_adresse, char* url_fichier)
{
    return 1;
    char chaine[1024] ;
    sprintf(chaine, "%s%s", url_adresse, url_fichier);
    //printf("Parsing html file \"%s\": http://%s%s\n",html,url_adresse,url_fichier);
    htinfo_state_url(chaine);
    return 1;
}
