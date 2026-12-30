// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "transferrow.h"

#include <algorithm>
#include <cstring>

// Reads an engine char array up to its NUL, never past its end.
template <size_t N> static QString fieldText(const char (&s)[N])
{
    return QString::fromUtf8(s, qstrnlen(s, N));
}


static QString elideMiddle(const QString &s)
{
    return s.length() > MAX_LEN_INPROGRESS ? s.left(16) + "..." + s.right(16) : s;
}


void fillStatsRow(t_StatsBuffer &row, const char *url_adr, const char *url_fil, qint64 done, qint64 total,
                  hts_transfer_state state)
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

    if (s == "/") {
        s = "";
    }

    // Host and folder, then the file name, as WinHTTrack's two columns.
    row.name = s.isEmpty() ? QString() : elideMiddle(s.left(pos)) + "/" + elideMiddle(s.mid(pos + 1));
    row.file = s;

    if (total > 0) {
        row.sizeTotal = total;
        row.size = done;
    } else if (state == HTS_TRANSFER_DONE) {
        row.sizeTotal = done;
        row.size = done;
    } else {
        const bool arriving = state == HTS_TRANSFER_RECEIVE || state == HTS_TRANSFER_FTP;
        row.sizeTotal = arriving ? -1 : 0; // only data arriving gets a busy bar
        row.size = done;
    }
}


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
            return QString("ftp: %1").arg(fieldText(t.info));

        case HTS_TRANSFER_DONE: {
            if (t.statuscode == HTTP_OK) {
                return cTranslator::translate(_READY);
            }

            if (t.statuscode >= 100 && t.statuscode <= 599) {
                char msg[256] = ""; // the engine keeps a non-empty msg for an unknown code
                infostatuscode_sized(msg, sizeof(msg), t.statuscode);
                return fieldText(msg);
            }

            return cTranslator::translate(_ERROR);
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


QString transferDetailsText(const TransferDetails &d)
{
    auto yesNo = [](bool b) {
        return QString(b ? "yes" : "no");
    };
    QString s = "Host: " + d.host + "\nFile: " + d.file + "\nName: " + d.savedAs + "\n";

    if (!d.location.isEmpty()) {
        s += "MoveToLocation: " + d.location + "\n";
    }

    s += "ContentType: " + d.contentType + "\nStatusCode: " + QString::number(d.statusCode) + "\n";
    s += "InternalStatus: " + d.state + "\n";

    if (!d.message.isEmpty()) {
        s += "StatusMessage: " + d.message + "\n";
    }

    s += "HTTP/1.1: " + yesNo(d.http11) + "\nChunkMode: " + yesNo(d.chunked) + "\n";

    if (d.chunkSize >= 0) {
        s += "CurrentChunkSize: " + QString::number(d.chunkSize) + "\n";
    }

    s += "TestMode: " + yesNo(d.testMode) + "\nHeadRequest: " + yesNo(d.headRequest) + "\n";
    s += "NotModified: " + yesNo(d.notModified) + "\nWriteToDisk: " + yesNo(d.toDisk) + "\n";
    s += "LocalFile: " + yesNo(d.localFile) + "\nSize: " + QString::number(d.size) + "\n";
    s += "TotalSize: " + (d.total >= 0 ? QString::number(d.total) : QString("unknown"));
    return s;
}

QString transferKey(const t_StatsBuffer &row)
{
    return row.id != 0 ? QString::number(row.id) : QString();
}

TransferDetails transferDetails(const hts_transfer &t)
{
    TransferDetails d;
    d.host = fieldText(t.url_adr);
    d.file = fieldText(t.url_fil);
    d.savedAs = fieldText(t.url_sav);
    d.location = fieldText(t.location);
    d.contentType = fieldText(t.mime);
    d.message = fieldText(t.msg);
    d.state = transferStatus(t);
    d.statusCode = t.statuscode;
    d.size = t.size_done;
    d.total = t.size_total;
    d.chunkSize = t.in_chunk ? t.chunk_size : -1;
    d.http11 = t.http11 != HTS_FALSE;
    d.chunked = t.chunked != HTS_FALSE;
    d.testMode = t.test_mode != HTS_FALSE;
    d.headRequest = t.head_request != HTS_FALSE;
    d.notModified = t.not_modified != HTS_FALSE;
    d.toDisk = t.is_write != HTS_FALSE;
    d.localFile = t.is_file != HTS_FALSE;
    return d;
}
