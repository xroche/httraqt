// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef TRANSFERROW_H
#define TRANSFERROW_H

#include <vector>
#include "httraqt.h"

/// Sets a progress row's name, tooltip path and bar from one transfer.
/// @param done is the number of bytes read so far.
/// @param total is the announced length, or 0 or less when it is unknown.
/// @param state DONE makes @p done the total. RECEIVE or FTP with no total gives a busy bar, and any other state an empty bar.
void fillStatsRow(t_StatsBuffer &row, const char *url_adr, const char *url_fil, qint64 done, qint64 total,
                  hts_transfer_state state);

/// One transfer as the details window shows it.
struct TransferDetails {
    QString host, file, savedAs, location, contentType, message, state;
    int statusCode = 0;
    qint64 size = 0, total = -1, chunkSize = -1; // -1 means unknown (total) or no current chunk (chunkSize)
    bool http11 = false, chunked = false, testMode = false, headRequest = false;
    bool notModified = false, toDisk = false, localFile = false;
};

/// Returns the details window's text: one "Name: value" line each, as WinHTTrack shows them.
QString transferDetailsText(const TransferDetails &d);

/// Returns the key that finds the same transfer in a later snapshot of the rows.
QString transferKey(const t_StatsBuffer &row);

/// Returns the details of an engine transfer.
TransferDetails transferDetails(const hts_transfer &t);

/// Returns the status label of a transfer, or an empty string to hide its row.
QString transferStatus(const hts_transfer &t);

/// Returns the @p n rows in display order: the slot the engine waits on first,
/// then receiving, setting up and finished transfers. The pointers point into @p rows.
std::vector<const hts_transfer *> transferDisplayOrder(const hts_transfer *rows, int n);

#endif
