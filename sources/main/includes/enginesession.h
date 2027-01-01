// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#ifndef ENGINESESSION_H
#define ENGINESESSION_H

#include <QMutex>
#include <QString>
#include <QStringList>
#include <QThread>

#include <atomic>
#include <memory>

#include "htinterface.h"

#define NStatsBuffer     14

/// Holds one row of the progress page's transfer table.
struct t_StatsBuffer {
    QString name;
    QString file;
    QString strStatus;
    int slot = -1;      // slot and id: cancel key for httrack master
    unsigned int id = 0;
    QString url_adr;
    QString url_fil;
    qint64 size = 0;
    qint64 sizeTotal = 0; // -1: busy bar (receiving, length unknown); 0: nothing to show
    int offset = 0;
    QString details; // the text of the transfer details window
};

/// Holds the engine state that the GUI thread shares with the engine thread.
/// The main window keeps one, and each mirror resets it.
class HTTraQt;

class EngineSession
{
    public:
        /// Returns the running mirror's options, or nullptr when no mirror runs.
        httrackp *opt() const
        {
            return options.get();
        }

        /// Replaces the options with fresh ones. Call it on the GUI thread while no mirror runs.
        void newOpt()
        {
            Q_ASSERT(!running());
            options.reset(hts_create_opt());
        }

        /// Frees the options. Call it on the GUI thread, once hts_wait_stopped() has returned.
        void freeOpt()
        {
            options.reset();
        }

        /// Is a mirror thread started and not yet cleaned up?
        bool running() const
        {
            return thread != nullptr;
        }

        /// Zeroes the statistics. Call it on the GUI thread before the engine thread starts.
        void resetInfo()
        {
            info = t_InpInfo{};
        }

        /// Empties the transfer rows. Call it with mutex held, or before the engine thread starts.
        void clearRows()
        {
            for (t_StatsBuffer &row : rows) {
                row = t_StatsBuffer{};
            }
        }

        /// The window whose dialogs and Pause item the engine's questions use. It outlives every mirror.
        HTTraQt *window = nullptr;
        /// Runs httraq_main(). It is null between mirrors.
        std::unique_ptr<QThread> thread;
        /// The engine's arguments, without argv[0]. They are set before the engine thread starts.
        QStringList args;

        // The GUI thread clears these flags before each mirror.
        /// Has the engine ended? The engine thread sets it and the GUI thread reads it.
        std::atomic<bool> ended{false};
        /// Was Stop pressed? The GUI thread sets it.
        std::atomic<bool> stopRequested{false};
        /// Was Stop pressed a second time? The engine thread reads it, and then ends the mirror at once.
        std::atomic<bool> abortRequested{false};
        /// Is File > Pause transfer ticked? The engine thread reads it while the engine is paused.
        std::atomic<bool> pauseHeld{false};

        /// This mutex guards info and rows.
        QMutex mutex;
        /// Holds the mirror's statistics.
        t_InpInfo info{};
        /// Holds the progress page's transfer rows.
        t_StatsBuffer rows[NStatsBuffer];

    private:
        struct OptFree {
            void operator()(httrackp *o) const
            {
                hts_free_opt(o);
            }
        };

        std::unique_ptr<httrackp, OptFree> options;
};

#endif
