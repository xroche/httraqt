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
#include "includes/transferrow.h"
#include "includes/LinkDialog.h"
#include "includes/enginepause.h"
#include "includes/attention.h"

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
        attentionAlert(mainWidget, 0);
        ans = MessageBox::exec(NULL, cTranslator::translate(_QUEST), q, QMessageBox::Question);
    }, Qt::BlockingQueuedConnection);

    return ans == QMessageBox::Yes ? "Y" : "N";
}


const char* __cdecl wrapper_query3(t_hts_callbackarg* carg, httrackp *opt, const char* question)
{
    // The engine splits the host, so the menu matches the filter it adds.
    const QStringList scopes = LinkDialog::hostScopes(question);
    const QString q = QString::fromUtf8(question);
    // The engine reads the answer after this returns, and only its own thread calls here.
    static QByteArray ans;
    ans = "";

    QMetaObject::invokeMethod(mainWidget, [&q, &scopes]() {
        if (mainWidget->soft_term_requested) {
            return; // a stopped mirror asks nobody, and ignores the link
        }

        LinkDialog d(q, scopes, mainWidget);
        attentionAlert(mainWidget, 0);
        d.exec();
        ans = d.answer();
    }, Qt::BlockingQueuedConnection);

    return ans.constData();
}


void __cdecl wrapper_pause(t_hts_callbackarg* carg, httrackp *opt, const char* lockfile)
{
    const QString lock = QString::fromUtf8(lockfile);

    QMetaObject::invokeMethod(mainWidget, []() {
        if (!mainWidget->soft_term_requested && !mainWidget->pauseOptAct->isChecked()) {
            mainWidget->pauseOptAct->trigger();
        }
    }, Qt::BlockingQueuedConnection);

    bool held = true;
    waitEnginePause(lock, [&held]() {
        return held = mainWidget->pauseHeld.load();
    });

    // Only a hand-deleted lock unticks Pause, because an untick or Add URL clears held.
    if (held) {
        QMetaObject::invokeMethod(mainWidget, []() {
            if (!mainWidget->soft_term_requested && mainWidget->pauseOptAct->isChecked()) {
                mainWidget->pauseOptAct->trigger();
            }
        });
    }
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


// This hook only shows the start countdown.
int __cdecl wrapper_loop(t_hts_callbackarg* carg, httrackp *opt, lien_back* back, int back_max, int back_index, int lien_tot,  int lien_ntot, int stat_time, hts_stat_struct* stats)
{
    // The wait for a scheduled start passes no statistics, and the seconds left in stat_time.
    if (stats == NULL && back_max > 0) {
        mainWidget->mutex.lock();
        mainWidget->SInfo.stat_nsocket = -1;
        mainWidget->SInfo.stat_time = qMax(stat_time, 0); // the last call, when the wait ends, passes -1

        if (mainWidget->SInfo.ft <= 0) {
            mainWidget->SInfo.ft = stat_time; // the whole wait, which the countdown bar spans
        }

        mainWidget->SInfo.refresh = 1;
        mainWidget->mutex.unlock();
    }

    return 1;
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

    if (stat_time > 0) {
        info.rate = (int)(st.HTS_TOTAL_RECV / stat_time);
    }

    // The count may grow between the two calls.
    std::vector<hts_transfer> rows;
    int n = HTS_GET_TRANSFERS(opt, (hts_transfer *) NULL, 0);

    if (n > 0) {
        rows.resize(n);
        n = qMin(HTS_GET_TRANSFERS(opt, rows.data(), rows.size()), (int) rows.size());
    }

    mainWidget->clearStatsBuffer();
    int index = 0;

    for (const hts_transfer *t : transferDisplayOrder(rows.data(), n)) {
        QString status = transferStatus(*t);

        if (status.isEmpty()) {
            continue;
        }

        if (index == NStatsBuffer) {
            break;
        }

        t_StatsBuffer &row = mainWidget->StatsBuffer[index++];
        row.strStatus = status;
        row.slot = t->slot;
        row.id = t->id;
        fillStatsRow(row, t->url_adr, t->url_fil, t->size_done, t->size_total,
                     t->state == HTS_TRANSFER_DONE);
        row.details = transferDetailsText(transferDetails(*t));
    }

    info.refresh = 1;
}


#ifdef HTTRAQT_LOGIN_BROWSER_BUILT
// Crawl thread: pauses for a login wall on a bundle's host, once per bundle, and hands it to the GUI.
static hts_challenge_action __cdecl wrapper_challenge(t_hts_callbackarg *carg, httrackp *opt,
        const hts_challenge *c)
{
    (void) carg;
    (void) opt;
    const bool hasBundle = c->bundle != NULL;
    const bool hitsLogin = c->hits_login != HTS_FALSE;
    const bool looksLikeLogin = c->looks_like_login != HTS_FALSE;
    const bool bot = c->reason == HTS_CHALLENGE_BOT;

    if (!reloginWanted(hasBundle, hitsLogin, looksLikeLogin, bot)) {
        return HTS_CHALLENGE_CONTINUE;
    }

    ReloginRequest r;
    r.bundle = QString::fromUtf8(c->bundle);
    r.login = QString::fromUtf8(c->login);
    r.open = QUrl(QString::fromUtf8(c->target));
    r.start = QString::fromUtf8(c->bundle_url);
    return mainWidget->postRelogin(r) ? HTS_CHALLENGE_PAUSE : HTS_CHALLENGE_CONTINUE;
}
#endif


void httraq_main()
{
    mainWidget->termine = 0;
    mainWidget->termine_requested = 0;
    mainWidget->shell_terminated = 0;

    {
        CHAIN_FUNCTION(mainWidget->global_opt, init, wrapper_init, NULL);
        CHAIN_FUNCTION(mainWidget->global_opt, end,  wrapper_end, NULL);
        CHAIN_FUNCTION(mainWidget->global_opt, query2, wrapper_query2, NULL);
        CHAIN_FUNCTION(mainWidget->global_opt, query3, wrapper_query3, NULL);
        CHAIN_FUNCTION(mainWidget->global_opt, pause, wrapper_pause, NULL);
        CHAIN_FUNCTION(mainWidget->global_opt, loop,  wrapper_loop, NULL);
#ifdef HTTRAQT_LOGIN_BROWSER_BUILT

        if (mainWidget->reloginOn) {
            CHAIN_FUNCTION(mainWidget->global_opt, challenge, wrapper_challenge, NULL);
        }

#endif

        string cmdPar = mainWidget->cmdOpt.toStdString();
        int argc = 0;
        char **argv = hts_split_command("httraqt", cmdPar.c_str(), &argc);

        if (argv != NULL) {
            hts_main2(argc, argv, mainWidget->global_opt);
            hts_free(argv);

            // threadFinished() frees the opt, so the engine's FTP workers must be gone first.
            while (!hts_wait_stopped(mainWidget->global_opt, 1000)) {
            }
        }
    }
    mainWidget->termine = 1;
}

