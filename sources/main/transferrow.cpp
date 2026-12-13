// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "transferrow.h"

#include <algorithm>
#include <cstring>

void fillStatsRow(t_StatsBuffer &row, const char *url_adr, const char *url_fil, qint64 done, qint64 total,
                  bool complete)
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
        row.size = done;
    } else if (complete) {
        row.sizeTotal = done;
        row.size = done;
    } else {
        // Cycle the bar every 8 KiB when the length is unknown.
        row.sizeTotal = 8192;
        row.size = done % 8192;
    }
}

#ifdef HTTRACK_VERSION_NUMBER

QString transferStatus(const hts_transfer &t)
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

        case HTS_TRANSFER_DONE: {
            if (t.statuscode == HTTP_OK) {
                return cTranslator::translate(_READY);
            }

            if (t.statuscode >= 100 && t.statuscode <= 599) {
                char msg[256];
                infostatuscode_sized(msg, sizeof(msg), t.statuscode);
                return msg;
            }

            return QString();
        }

        // An idle keep-alive socket transfers nothing, so it gets no row, like an unknown state.
        default:
            return QString();
    }
}


static int displayRank(const hts_transfer &t)
{
    int rank = t.state == HTS_TRANSFER_RECEIVE ? 0 : t.state == HTS_TRANSFER_DONE ? 2 : 1;
    return t.current ? rank : rank + 3;
}


std::vector<const hts_transfer *> transferDisplayOrder(const hts_transfer *rows, int n)
{
    std::vector<const hts_transfer *> order;

    for (int i = 0; i < n; i++) {
        order.push_back(&rows[i]);
    }

    std::stable_sort(order.begin(), order.end(), [](const hts_transfer * a, const hts_transfer * b) {
        return displayRank(*a) < displayRank(*b);
    });
    return order;
}

#endif
