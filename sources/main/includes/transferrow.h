// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef TRANSFERROW_H
#define TRANSFERROW_H

#include <vector>
#include "httraqt.h"

/// Sets a progress row's name, tooltip path and bar from one transfer.
/// @param done is the number of bytes read so far.
/// @param total is the announced length, or 0 or less when it is unknown.
/// @param complete is the transfer over, so that @p done is the whole file?
void fillStatsRow(t_StatsBuffer &row, const char *url_adr, const char *url_fil, qint64 done, qint64 total,
                  bool complete);

#ifdef HTTRACK_VERSION_NUMBER
/// Returns the status label of a transfer, or an empty string to hide its row.
QString transferStatus(const hts_transfer &t);

/// Returns the @p n rows in display order: the slot the engine waits on first,
/// then receiving, setting up and finished transfers. The pointers point into @p rows.
std::vector<const hts_transfer *> transferDisplayOrder(const hts_transfer *rows, int n);
#endif

#endif
