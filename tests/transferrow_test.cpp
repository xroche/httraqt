// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <cstring>
#include "transferrow.h"
#include "check.h"

int MessageBox::exec(QWidget *, const QString &, const QString &, QMessageBox::Icon, QMessageBox::StandardButton, const QString &, const QString &)
{
    return 0;
}

static void testFillStatsRow()
{
    t_StatsBuffer row;

    fillStatsRow(row, "file://", "/tmp/a.html", 10, 100, HTS_TRANSFER_RECEIVE);
    expect(row.file == "localhost/tmp/a.html" && row.name == "localhost/tmp/a.html", "file:// shows as localhost");
    expect(row.size == 10 && row.sizeTotal == 100, "a known length is the bar's range");

    fillStatsRow(row, "example.com", "x.bin", 20000, -1, HTS_TRANSFER_RECEIVE);
    expect(row.file == "example.com/x.bin", "a path without a leading slash gets one");
    expect(row.size == 20000 && row.sizeTotal == -1, "an unknown length stays unknown");
    fillStatsRow(row, "example.com", "x.bin", 20000, -1, HTS_TRANSFER_FTP);
    expect(row.sizeTotal == -1, "an FTP transfer of unknown length gets a busy bar");

    for (hts_transfer_state s : {HTS_TRANSFER_DNS, HTS_TRANSFER_CONNECTING, HTS_TRANSFER_TLS, HTS_TRANSFER_REQUEST}) {
        fillStatsRow(row, "example.com", "x.bin", 0, -1, s);
        expect(row.sizeTotal == 0, "a transfer not yet receiving has an empty bar");
    }

    fillStatsRow(row, "example.com", "/x.bin", 9000, -1, HTS_TRANSFER_DONE);
    expect(row.size == 9000 && row.sizeTotal == 9000, "a complete transfer fills the bar");

    fillStatsRow(row, "example.com", "/dir/sub/page.html", 0, -1, HTS_TRANSFER_RECEIVE);
    expect(row.name == "example.com/dir/sub/page.html", "a row shows the host and folder, then the file name");

    fillStatsRow(row, "example.com", "/", 0, -1, HTS_TRANSFER_RECEIVE);
    expect(row.name == "example.com/", "a directory URL shows the whole URL");

    fillStatsRow(row, "", "/", 0, -1, HTS_TRANSFER_RECEIVE);
    expect(row.name.isEmpty() && row.file.isEmpty(), "a bare / has no name");

    const QString atLimit = QString(MAX_LEN_INPROGRESS, QLatin1Char('b'));
    fillStatsRow(row, "example.com", ("/" + atLimit).toLatin1().constData(), 0, -1, HTS_TRANSFER_RECEIVE);
    expect(row.name == "example.com/" + atLimit, "a name of the maximum length is kept whole");
    fillStatsRow(row, "example.com", ("/" + atLimit + "c").toLatin1().constData(), 0, -1, HTS_TRANSFER_RECEIVE);
    expect(row.name == "example.com/" + atLimit.left(16) + "..." + QString(atLimit + "c").right(16),
           "a name one character over the maximum is cut");

    const QString longName = QString(MAX_LEN_INPROGRESS, QLatin1Char('a')) + "-end.html";
    fillStatsRow(row, "example.com", ("/" + longName).toLatin1().constData(), 0, -1, HTS_TRANSFER_RECEIVE);
    expect(row.name == "example.com/" + longName.left(16) + "..." + longName.right(16),
           "a long name keeps its first and last 16 characters");

    fillStatsRow(row, "example.com", ("/" + longName + "/a.html").toLatin1().constData(), 0, -1, HTS_TRANSFER_RECEIVE);
    const QString folder = "example.com/" + longName;
    expect(row.name == folder.left(16) + "..." + folder.right(16) + "/a.html",
           "a long folder keeps its first and last 16 characters");
}

static hts_transfer transfer(int slot, hts_transfer_state state, bool current = false, int statuscode = 0)
{
    hts_transfer t;
    std::memset(&t, 0, sizeof(t));
    t.slot = slot;
    t.state = state;
    t.current = current ? HTS_TRUE : HTS_FALSE;
    t.statuscode = statuscode;
    return t;
}

static void testTransferStatus()
{
    expect(transferStatus(transfer(0, HTS_TRANSFER_RECEIVE)) == cTranslator::translate(_RECEIVE), "receiving");
    expect(transferStatus(transfer(0, HTS_TRANSFER_REQUEST)) == cTranslator::translate(_REQUEST), "request");
    expect(transferStatus(transfer(0, HTS_TRANSFER_CONNECTING)) == cTranslator::translate(_CONNECT), "connecting");
    expect(transferStatus(transfer(0, HTS_TRANSFER_TLS)) == cTranslator::translate(_CONNECT), "TLS shows as connecting");
    expect(transferStatus(transfer(0, HTS_TRANSFER_DNS)) == cTranslator::translate(_SEARCH), "DNS");
    expect(transferStatus(transfer(0, HTS_TRANSFER_DONE, false, 200)) == cTranslator::translate(_READY), "200 is ready");

    const QString notFound = transferStatus(transfer(0, HTS_TRANSFER_DONE, false, 404));
    char engineText[256] = "";
    infostatuscode_sized(engineText, sizeof(engineText), 404);
    expect(notFound == engineText && notFound != cTranslator::translate(_READY), "404 shows the engine's text");
    const QString error = cTranslator::translate(_ERROR);
    expect(error == "error", "the error label is WinHTTrack's");
    char unknownText[256] = "";
    infostatuscode_sized(unknownText, sizeof(unknownText), 599);
    // The 407 call leaves its text in the stack slot the 599 call reuses.
    expect(transferStatus(transfer(0, HTS_TRANSFER_DONE, false, 407)) != unknownText, "407 has its own text");
    expect(transferStatus(transfer(0, HTS_TRANSFER_DONE, false, 599)) == unknownText,
           "an unknown code shows the engine's unknown text, not stale stack bytes");
    expect(transferStatus(transfer(0, HTS_TRANSFER_DONE, false, 600)) == error, "a code above 599 is an error");
    expect(transferStatus(transfer(0, HTS_TRANSFER_DONE, false, -2)) == error, "an engine error code is an error");
    expect(transferStatus(transfer(0, HTS_TRANSFER_KEEPALIVE)).isEmpty(), "an idle keep-alive socket is hidden");
    expect(transferStatus(transfer(0, HTS_TRANSFER_OTHER)).isEmpty(), "an unknown state is hidden");

    hts_transfer ftp = transfer(0, HTS_TRANSFER_FTP);
    std::strcpy(ftp.info, "LIST");
    expect(transferStatus(ftp) == "ftp: LIST", "FTP shows its info text");
    std::memset(ftp.info, 'x', sizeof(ftp.info));
    ftp.http11 = HTS_TRUE;
    expect(transferStatus(ftp) == "ftp: " + QString(sizeof(ftp.info), 'x'), "an unterminated info stops at its end");
}

static void testTransferDetails()
{
    hts_transfer t = transfer(3, HTS_TRANSFER_RECEIVE, false, 200);
    std::strcpy(t.url_adr, "example.com");
    std::strcpy(t.url_fil, "/a.html");
    std::strcpy(t.url_sav, "/tmp/a.html");
    std::strcpy(t.mime, "text/html");
    t.size_done = 10;
    t.size_total = -1;
    t.http11 = HTS_TRUE;
    t.is_write = HTS_TRUE;
    t.chunk_size = 99; // ignored outside a chunk
    const QString text = transferDetailsText(transferDetails(t));
    expect(text == "Host: example.com\nFile: /a.html\nName: /tmp/a.html\nContentType: text/html\nStatusCode: 200\n"
           "InternalStatus: " + cTranslator::translate(_RECEIVE) + "\nHTTP/1.1: yes\nChunkMode: no\nTestMode: no\n"
           "HeadRequest: no\nNotModified: no\nWriteToDisk: yes\nLocalFile: no\nSize: 10\nTotalSize: unknown",
           "a receiving transfer, with no optional line");

    std::strcpy(t.location, "http://example.com/b.html");
    std::strcpy(t.msg, "Moved");
    t.http11 = t.is_write = HTS_FALSE;
    t.in_chunk = t.test_mode = t.is_file = HTS_TRUE;
    t.size_total = 20;
    const QString inChunk = transferDetailsText(transferDetails(t));
    expect(inChunk.contains("\nMoveToLocation: http://example.com/b.html\n") && inChunk.contains("\nStatusMessage: Moved\n")
           && inChunk.contains("\nHTTP/1.1: no\nChunkMode: no\nCurrentChunkSize: 99\nTestMode: yes\nHeadRequest: no\n"
                               "NotModified: no\nWriteToDisk: no\nLocalFile: yes\n")
           && inChunk.endsWith("\nTotalSize: 20"),
           "inside a chunk, a test, from a file");

    t.in_chunk = t.test_mode = t.is_file = HTS_FALSE;
    t.chunked = t.head_request = t.not_modified = HTS_TRUE;
    expect(transferDetailsText(transferDetails(t)).contains("\nChunkMode: yes\nTestMode: no\nHeadRequest: yes\nNotModified: yes\n"),
           "a chunked reply between chunks, a HEAD, not modified");
}

static void testTransferDisplayOrder()
{
    const hts_transfer rows[] = {
        transfer(0, HTS_TRANSFER_DONE),
        transfer(1, HTS_TRANSFER_CONNECTING),
        transfer(2, HTS_TRANSFER_RECEIVE),
        transfer(3, HTS_TRANSFER_DONE, true),
        transfer(4, HTS_TRANSFER_DNS),
        transfer(5, HTS_TRANSFER_RECEIVE),
    };
    const int expected[] = {3, 2, 5, 1, 4, 0};
    std::vector<const hts_transfer *> order = transferDisplayOrder(rows, 6);
    bool same = order.size() == 6;

    for (size_t i = 0; same && i < order.size(); i++) {
        same = order[i]->slot == expected[i];
    }

    expect(same, "current slot first, then receiving, setting up and finished, each in engine order");
    expect(transferDisplayOrder(rows, 0).empty(), "no rows give an empty order");

    // A short list can hide an unstable sort.
    std::vector<hts_transfer> many;

    for (int i = 0; i < 40; i++) {
        many.push_back(transfer(i, i % 2 ? HTS_TRANSFER_DONE : HTS_TRANSFER_RECEIVE));
    }

    order = transferDisplayOrder(many.data(), (int) many.size());
    same = order.size() == many.size();

    for (size_t i = 0; same && i < order.size(); i++) {
        same = order[i]->slot == (int)(i < 20 ? 2 * i : 2 * (i - 20) + 1);
    }

    expect(same, "rows of one rank keep the engine order");
}

int main()
{
    testFillStatsRow();
    testTransferStatus();
    testTransferDisplayOrder();
    testTransferDetails();

    TransferDetails d;
    d.host = "h";
    d.state = "s";
    d.statusCode = 404;
    expect(transferDetailsText(d) == "Host: h\nFile: \nName: \nContentType: \nStatusCode: 404\nInternalStatus: s\n"
           "HTTP/1.1: no\nChunkMode: no\nTestMode: no\nHeadRequest: no\nNotModified: no\nWriteToDisk: no\n"
           "LocalFile: no\nSize: 0\nTotalSize: unknown", "the text on every engine");

    t_StatsBuffer row;
    row.id = 7;
    expect(transferKey(row) == "7", "the engine id finds a transfer");
    row.id = 0;
    expect(transferKey(row).isEmpty(), "an empty row has no key");

    if (failures == 0) {
        std::printf("transferrow: all tests passed\n");
    }

    return exitCode();
}
