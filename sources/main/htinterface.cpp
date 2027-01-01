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
#include "includes/resourcedirs.h"
#include "includes/enginepause.h"
#include "includes/attention.h"

#include "includes/cmdquote.h"
#include <QMutexLocker>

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


void wrapper_init(t_hts_callbackarg *)
{
    wrapper_loop(nullptr, nullptr, nullptr, 0, 0, 0, 0, 0, nullptr);
}


const char* wrapper_query2(t_hts_callbackarg *, httrackp *, const char* question)
{
    // Called on the engine thread, and Qt widgets live on the GUI thread.
    const QString q = QString::fromUtf8(question);
    int ans = QMessageBox::No;

    QMetaObject::invokeMethod(mainWidget, [&q, &ans]() {
        attentionAlert(mainWidget, 0);
        ans = MessageBox::exec(mainWidget, QStringLiteral(PROGRAM_NAME), q, QMessageBox::Question, QMessageBox::Yes,
                               cTranslator::translate(_CONTINUE), cTranslator::translate(_STOP_VERB));
    }, Qt::BlockingQueuedConnection);

    return ans == QMessageBox::Yes ? "Y" : "N";
}


const char* wrapper_query3(t_hts_callbackarg *, httrackp *, const char* question)
{
    // The engine splits the host, so the menu matches the filter it adds.
    const QStringList scopes = LinkDialog::hostScopes(question);
    const QString q = QString::fromUtf8(question);
    // The engine reads the answer after this returns, and only its own thread calls here.
    static QByteArray ans;
    ans = "";

    QMetaObject::invokeMethod(mainWidget, [&q, &scopes]() {
        if (mainWidget->engine.stopRequested) {
            return; // a stopped mirror asks nobody, and ignores the link
        }

        LinkDialog d(q, scopes, mainWidget);
        mainWidget->addHelpKey(&d, guideUrl(mainWidget->helpDirs, wizardHelpTopic(2))); // the "+ questions" mode is on the address page
        attentionAlert(mainWidget, 0);
        d.exec();
        ans = d.answer();
    }, Qt::BlockingQueuedConnection);

    return ans.constData();
}


void wrapper_pause(t_hts_callbackarg *, httrackp *, const char* lockfile)
{
    const QString lock = QString::fromUtf8(lockfile);

    QMetaObject::invokeMethod(mainWidget, []() {
        if (!mainWidget->engine.stopRequested && !mainWidget->pauseOptAct->isChecked()) {
            mainWidget->pauseOptAct->trigger();
        }
    }, Qt::BlockingQueuedConnection);

    bool held = true;
    waitEnginePause(lock, [&held]() {
        return held = mainWidget->engine.pauseHeld.load();
    });

    // Only a hand-deleted lock unticks Pause, because an untick or Add URL clears held.
    if (held) {
        QMetaObject::invokeMethod(mainWidget, []() {
            if (!mainWidget->engine.stopRequested && mainWidget->pauseOptAct->isChecked()) {
                mainWidget->pauseOptAct->trigger();
            }
        });
    }
}


int  wrapper_end(t_hts_callbackarg *, httrackp *)
{
    mainWidget->engine.ended = true;

    return 1;
}


// This hook shows the start countdown, and aborts the mirror after a second Stop.
int wrapper_loop(t_hts_callbackarg *, httrackp *, lien_back *, int back_max, int, int, int, int stat_time, hts_stat_struct* stats)
{
    // The wait for a scheduled start passes no statistics, and the seconds left in stat_time.
    if (stats == nullptr && back_max > 0) {
        QMutexLocker lock(&mainWidget->engine.mutex);
        mainWidget->engine.info.stat_nsocket = -1;
        mainWidget->engine.info.stat_time = qMax(stat_time, 0); // the last call, when the wait ends, passes -1

        if (mainWidget->engine.info.ft <= 0) {
            mainWidget->engine.info.ft = stat_time; // the whole wait, which the countdown bar spans
        }

        mainWidget->engine.info.refresh = 1;
    }

    return mainWidget->engine.abortRequested ? 0 : 1;
}


void pollEngine()
{
    httrackp *opt = mainWidget->engine.opt();
    hts_mirror_stats ms;

    if (opt == nullptr || HTS_GET_STATS_COPY(opt, &ms) != 1) {
        return;
    }

    const hts_stat_struct &st = ms.stat;
    t_InpInfo &info = mainWidget->engine.info;
    int stat_time = st.stat_timestart > 0 ? static_cast<int>(time(nullptr) - st.stat_timestart) : 0;

    info.stat_written = st.stat_files;
    info.stat_updated = st.stat_updated_files;
    info.stat_errors = st.stat_errors;
    info.stat_back = st.nbk;
    info.stat_nsocket = st.stat_nsocket;
    info.stat_bytes = st.nb;
    info.stat_time = stat_time;
    info.lien_tot = ms.lien_tot;
    info.lien_n = ms.lien_n;
    info.irate = static_cast<int>(st.rate);

    if (stat_time > 0) {
        info.rate = static_cast<int>(st.HTS_TOTAL_RECV / stat_time);
    }

    // The count may grow between the two calls.
    std::vector<hts_transfer> rows;
    int n = HTS_GET_TRANSFERS(opt, static_cast<hts_transfer *>(nullptr), 0);

    if (n > 0) {
        rows.resize(n);
        n = qMin(HTS_GET_TRANSFERS(opt, rows.data(), rows.size()), static_cast<int>(rows.size()));
    }

    mainWidget->engine.clearRows();
    int index = 0;

    for (const hts_transfer *t : transferDisplayOrder(rows.data(), n)) {
        QString status = transferStatus(*t);

        if (status.isEmpty()) {
            continue;
        }

        if (index == NStatsBuffer) {
            break;
        }

        t_StatsBuffer &row = mainWidget->engine.rows[index++];
        row.strStatus = status;
        row.slot = t->slot;
        row.id = t->id;
        fillStatsRow(row, t->url_adr, t->url_fil, t->size_done, t->size_total, t->state);
        row.details = transferDetailsText(transferDetails(*t));
    }

    info.refresh = 1;
}


// Crawl thread: pauses for a login wall on a bundle's host, once per bundle, and hands it to the GUI.
hts_challenge_action wrapper_challenge(t_hts_callbackarg *carg, httrackp *opt,
        const hts_challenge *c)
{
    (void) carg;
    (void) opt;
    const QUrl target(QString::fromUtf8(c->target));
    const bool hitsLogin = c->hits_login != HTS_FALSE;
    const bool looksLikeLogin = c->looks_like_login != HTS_FALSE;
    const bool bot = c->reason == HTS_CHALLENGE_BOT;

    if (!reloginWanted(c->bundle, c->bundle_url, isWebUrl(target), hitsLogin, looksLikeLogin, bot)) {
        return HTS_CHALLENGE_CONTINUE;
    }

    ReloginRequest r;
    r.bundle = QString::fromUtf8(c->bundle);
    r.login = QString::fromUtf8(c->login);
    r.open = target;
    r.start = QString::fromUtf8(c->bundle_url);
    return mainWidget->postRelogin(r) ? HTS_CHALLENGE_PAUSE : HTS_CHALLENGE_CONTINUE;
}


void httraq_main()
{
    {
        CHAIN_FUNCTION(mainWidget->engine.opt(), init, wrapper_init, nullptr);
        CHAIN_FUNCTION(mainWidget->engine.opt(), end,  wrapper_end, nullptr);
        CHAIN_FUNCTION(mainWidget->engine.opt(), query2, wrapper_query2, nullptr);
        CHAIN_FUNCTION(mainWidget->engine.opt(), query3, wrapper_query3, nullptr);
        CHAIN_FUNCTION(mainWidget->engine.opt(), pause, wrapper_pause, nullptr);
        CHAIN_FUNCTION(mainWidget->engine.opt(), loop,  wrapper_loop, nullptr);

        if (mainWidget->reloginOn) {
            CHAIN_FUNCTION(mainWidget->engine.opt(), challenge, wrapper_challenge, nullptr);
        }

        QByteArrayList words = commandArgv("httraqt", mainWidget->engine.args);
        std::vector<char *> argv;

        for (QByteArray &w : words) {
            argv.push_back(w.data());
        }

        argv.push_back(nullptr);
        hts_main2(int(words.size()), argv.data(), mainWidget->engine.opt());

        // threadFinished() frees the opt, so the engine's FTP workers must be gone first.
        while (!hts_wait_stopped(mainWidget->engine.opt(), 1000)) {
        }
    }
    mainWidget->engine.ended = true;
}

