// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QUrlQuery>
#include <httrack-library.h>
#include "engineinfo.h"
#include "check.h"
#include "version.h"
#include "versionlabel.h"

// Returns the field ids of the issue form at @p path.
static QSet<QString> formIds(const QString &path)
{
    QSet<QString> ids;
    QFile f(path);

    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        const QRegularExpression id(QStringLiteral("^\\s+id:\\s*([\\w-]+)\\s*$"), QRegularExpression::MultilineOption);

        for (QRegularExpressionMatchIterator it = id.globalMatch(QString::fromUtf8(f.readAll())); it.hasNext();) {
            ids << it.next().captured(1);
        }
    }

    return ids;
}

// Returns the query keys of @p url, including "template".
static QSet<QString> keys(const QUrl &url)
{
    QSet<QString> k;

    for (const QPair<QString, QString> &item : QUrlQuery(url).queryItems()) {
        k << item.first;
    }

    return k;
}

int main(int argc, char **argv)
{
    hts_init();

    if (argc != 2) {
        std::printf("usage: bugreport_test <bug.yml>\n");
        return 1;
    }

    const QUrl plain = bugReportUrl();
    const QString text = plain.toString(QUrl::FullyEncoded);
    expect(text.startsWith("https://github.com/xroche/httraqt/issues/new?template=bug.yml&"), "the bug form's new-issue page");

    // The app fills these ids, and the reporter the others.
    const QSet<QString> ids = formIds(QString::fromLocal8Bit(argv[1]));
    const QSet<QString> byHand{"what", "source", "log", "private"};
    expect(!ids.isEmpty(), "bug.yml has ids");
    const QSet<QString> filled = keys(bugReportUrl("x"));
    expect(filled == (ids - byHand) + QSet<QString> {"template"},
           qPrintable("the URL fills exactly bug.yml's ids, less the ones the reporter fills: " + QStringList(filled.values()).join(", ")));
    expect(byHand - ids == QSet<QString>(), "bug.yml still has the ids the reporter fills");

    const QUrlQuery query(plain);
    expect(query.queryItemValue("httraqt", QUrl::FullyDecoded) == HTTQTVERSION_LABEL, "the HTTraQt version");
    expect(query.queryItemValue("httrack", QUrl::FullyDecoded).startsWith(QString::fromUtf8(hts_version())), "the engine version");
    expect(query.queryItemValue("qt", QUrl::FullyDecoded) == qVersion(), "the Qt version");
    expect(!query.queryItemValue("os", QUrl::FullyDecoded).isEmpty(), "the operating system");
    expect(!query.hasQueryItem("crash"), "no crash field without a crash");

    // GitHub reads a raw '+' as a space.
    const QString odd = "C++ & a=b #1 50% é\U0001F600";
    const QUrl withCrash = bugReportUrl(odd);
    const QString encoded = withCrash.toString(QUrl::FullyEncoded);
    expect(encoded.contains("&crash=C%2B%2B%20%26%20a%3Db%20%231%2050%25%20"), qPrintable("reserved characters are encoded: " + encoded));
    expect(!encoded.section("?", 1).contains('+'), "no raw '+' in the query");
    expect(QUrlQuery(withCrash).queryItemValue("crash", QUrl::FullyDecoded) == odd, "the crash text round-trips");

    // The whole URL stays under 2000 characters, and crash is what gets cut.
    const QString emoji = QString::fromUtf8("\xF0\x9F\x98\x80");

    for (const QString &huge : {QString(5000, 'a'), QString(5000, QChar(0x00E9)), QString(3000, '+'), emoji.repeated(2000)}) {
        const QUrl cut = bugReportUrl(huge);
        const QUrlQuery cutQuery(cut);
        const QString crash = cutQuery.queryItemValue("crash", QUrl::FullyDecoded);
        const qsizetype length = cut.toString(QUrl::FullyEncoded).size();
        expect(length < 2000, qPrintable(QString("a huge crash keeps the URL under 2000: %1").arg(length)));
        const qsizetype step = QUrl::toPercentEncoding(huge.left(huge.at(0).isHighSurrogate() ? 2 : 1)).size();
        expect(length > 1999 - step, qPrintable(QString("the cut keeps all the crash text that fits: %1").arg(length)));
        expect(!crash.isEmpty() && huge.startsWith(crash) && !crash.contains(QChar::ReplacementCharacter), "the crash text is a clean prefix");
        expect(cutQuery.queryItemValue("httraqt", QUrl::FullyDecoded) == HTTQTVERSION_LABEL && cutQuery.hasQueryItem("httrack")
               && cutQuery.hasQueryItem("os") && cutQuery.hasQueryItem("qt"), "a huge crash keeps the version fields");
    }

    if (failures == 0) {
        std::printf("bugreport: all checks passed\n");
    }

    return exitCode();
}
