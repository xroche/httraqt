// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "catalogs.h"
#include "httraqt.h"

int MessageBox::exec(void *, const QString &, const QString &, int)
{
    return 0;
}

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

// Ids outside the table must give an empty string.
static void expectOutOfRangeEmpty(const char *branch)
{
    const int count = _ENG_TEXT_END + 1; // engText ends with an empty entry

    for (int id : {count, count + 1, 3 * count, -1}) {
        if (!cTranslator::translate(id).isEmpty()) {
            std::printf("FAIL: %s translate(%d) is not empty (table size %d)\n", branch, id, count);
            failures++;
        }
    }
}

// The English text of each new tooltip must be an engine catalog key, or it stays untranslated.
static void expectTooltipsInCatalog(const QString &langDir)
{
    const QHash<QString, QString> pairs = readEnginePairs(langDir + "/English.txt");

    for (int id = _SCHEDULE_TIP; id <= _CLOSE_LOG_TIP; id++) {
        if (!pairs.contains(cTranslator::engText[id])) {
            std::printf("FAIL: tooltip %d is not in the engine catalog: %s\n", id, qPrintable(cTranslator::engText[id]));
            failures++;
        }
    }
}

// Every catalog's stop text must name the Stop button rather than WinHTTrack's Cancel.
static void expectStopNowNamesStop(const QString &langDir)
{
    for (const LangCatalog &c : listCatalogs({langDir})) {
        cTranslator t;
        t.loadTranslation(c.engineFile);
        const QString stop = cTranslator::translate(_STOP);
        const QString text = renameButton(cTranslator::translate(_STOPNOW), cTranslator::translate(_CANCEL), stop);

        // Uzbek glues a suffix to "Cancel", so its text stays as it is.
        if (c.fileBase == "Uzbek") {
            expect(text == cTranslator::translate(_STOPNOW), "Uzbek stop text is left alone");
        } else if (c.fileBase == "Turkish") {
            expect(text.contains("[" + stop + "]'u"), "Turkish suffix follows vowel harmony");
        }

        if (c.fileBase != "Uzbek"
            && (!text.contains(stop) || text.contains(cTranslator::translate(_CANCEL)) || text.contains("Cancel"))) {
            std::printf("FAIL: %s stop text does not name %s: %s\n", qPrintable(c.fileBase), qPrintable(stop),
                        qPrintable(text));
            failures++;
        }
    }
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        expectTooltipsInCatalog(QString::fromLocal8Bit(argv[1]));
        expectStopNowNamesStop(QString::fromLocal8Bit(argv[1]));
        return failures != 0;
    }

    if (cTranslator::translate(_PROG_NAME) != "HTTraQt" || cTranslator::translate(_BROWS_NAME) != "Browser name") {
        std::printf("FAIL: translate(_PROG_NAME) or translate(_BROWS_NAME) is wrong\n");
        failures++;
    }

    expectOutOfRangeEmpty("untranslated:");

    expect(renameButton(cTranslator::translate(_STOPNOW), "Cancel", "Stop")
           == "Finishing pending transfers - Select [Stop] to stop now!", "the stop text names [Stop]");
    expect(renameButton("Press Abbrechen!", "Abbrechen", "Stopp") == "Press Stopp!", "an unbracketed button is renamed");
    expect(renameButton("Press Cancel!", "Abbrechen", "Stopp") == "Press Stopp!", "an untranslated Cancel is renamed");
    expect(renameButton("Cancel, not Cancelled. Cancel", "X", "Stop") == "Stop, not Cancelled. Cancel",
           "only the first whole word is renamed");
    expect(renameButton("Press Cancelni", "X", "Stop") == "Press Cancelni", "part of a longer word is kept");
    expect(renameButton(QStringView(u"[\u0130ptal]'i se\u00e7in").toString(), "X", "Durdur")
           == QStringView(u"[Durdur]'u se\u00e7in").toString(), "a Turkish suffix follows the new name");
    expect(renameButton("[Cancel]'i", "X", "Devam") == QStringView(u"[Devam]'\u0131").toString(),
           "a back vowel gives a dotless i");

    // a merge that orders new ids differently in translator.h and engText still compiles
    expect(cTranslator::translate(_RULES_DROPPED).startsWith("HTTrack ignores")
           && cTranslator::translate(_START_ANYWAY) == "Start the mirror anyway?"
           && cTranslator::translate(_NOINDEXFILE) == "No 'index.html' file in %s!", "the newest ids keep their text");

    QTemporaryDir dir;
    auto write = [&dir](const char *name, const QByteArray &body) {
        QFile f(dir.filePath(name));
        expect(f.open(QIODevice::WriteOnly), "write a catalog fixture");
        f.write(body);
        return f.fileName();
    };
    cTranslator tr;

    // WinHTTrack becomes HTTraQt. The first of a repeated key wins, and a blank translation leaves English.
    const QString engine = write("Test.txt", "LANGUAGE_NAME\r\nTest\r\nBrowser name\r\nNavigateur\r\n"
                                 "Welcome to WinHTTrack!\r\nBienvenue dans WinHTTrack !\r\nBrowser name\r\nSecond\r\n"
                                 "C:\\\\My Web Sites\r\nC:\\\\Mes Sites Web\r\nStop WinHTTrack?\r\nStop WinHTTrack?\r\nAbout WinHTTrack Website Copier\r\nA propos de WINHTTrack\r\n"
                                 "TimeOut(s)\r\n \r\n"
                                 "* * MIRROR ERROR! * *\\r\\nHTTrack has detected that the current mirror is empty. If it was an update, the previous mirror has been restored.\\r\\nReason: the first page(s) either could not be found, or a connection problem occurred.\\r\\n=> Ensure that the website still exists, and/or check your proxy settings! <=\r\nVide\r\n");

    if (!tr.loadTranslation(engine)) {
        std::printf("FAIL: the engine catalog did not load\n");
        failures++;
    }

    const QList<QPair<int, QString> > want = {{_BROWS_NAME, "Navigateur"}, {_G30, "Bienvenue dans HTTraQt !"}, {_MIRROR_ERR, "Vide"},
        {_PROG_NAME, "HTTraQt"}, {_NR_CONN, "N# connections"}, {_STOPPROG, "Stop HTTraQt?"}, {L_K2, "A propos de HTTraQt"}, {_WORKDIR, QDir::homePath() + "/Mes Sites Web"}, {_TIMEOUTS, "TimeOut(s)"}, {_MAX_RATE, "Maximum transfer rate"}};

    for (const QPair<int, QString> &w : want) {
        if (cTranslator::translate(w.first) != w.second) {
            std::printf("FAIL: text %d is \"%s\", not \"%s\"\n", w.first, qPrintable(cTranslator::translate(w.first)), qPrintable(w.second));
            failures++;
        }
    }

    if (decodeCatalogText("C:\\\\My Web Sites") != QDir::homePath() + "/My Web Sites" || decodeCatalogText("a\\\\nb") != "a\\nb"
            || decodeCatalogText("->\\tc:\\\\mirror\\\\x") != "->\t" + QDir::homePath() + "/mirror/x" || decodeCatalogText("a &lt;b&gt;") != "a <b>") {
        std::printf("FAIL: decodeCatalogText(\"%s\")\n", qPrintable(decodeCatalogText("a\\\\nb")));
        failures++;
    }

    if (tr.loadTranslation(dir.filePath("none.txt")) || cTranslator::translate(_BROWS_NAME) != "Browser name") {
        std::printf("FAIL: a missing catalog must leave English\n");
        failures++;
    }

    write("English.txt", "LANGUAGE_NAME\nEnglish\nLANGUAGE_ISO\nen\n");
    write("Russian.txt", "LANGUAGE_NAME\n\xd0\xa0\xd1\x83\xd1\x81\xd1\x81\xd0\xba\xd0\xb8\xd0\xb9\nLANGUAGE_ISO\nru\n");
    write("Chinese-BIG5.txt", "LANGUAGE_NAME\nTrad\nLANGUAGE_ISO\nzh_TW\n");
    write("Chinese-Simplified.txt", "LANGUAGE_NAME\nSimp\nLANGUAGE_ISO\nzh\n");
    write("Norsk.txt", "LANGUAGE_NAME\nNorsk\nLANGUAGE_ISO\nno\n");
    write("Portugues.txt", "LANGUAGE_NAME\nPortugues\nLANGUAGE_ISO\npt\n");
    write("Portugues-Brasil.txt", "LANGUAGE_NAME\nBrasil\nLANGUAGE_ISO\npt_BR\n");
    // Only the first folder that has catalogs counts.
    QTemporaryDir later;
    QFile extra(later.filePath("Extra.txt"));
    expect(extra.open(QIODevice::WriteOnly), "write Extra.txt");
    extra.write("LANGUAGE_NAME\nExtra\nLANGUAGE_ISO\nxx\n");
    extra.close();
    const QVector<LangCatalog> cats = listCatalogs(QStringList() << dir.filePath("empty") << dir.path() << later.path());
    const int r = findCatalog(cats, "Russian");

    if (r < 0 || cats[r].engineFile != dir.filePath("Russian.txt") || cats[r].iso != "ru" || cats.size() != 8
            || findCatalog(cats, cats[r].name) != r || findCatalog(cats, "russian") != r || findCatalog(cats, "Klingon") != -1) {
        std::printf("FAIL: listCatalogs or findCatalog\n");
        failures++;
    }

    const QList<QPair<const char *, const char *> > locales = {{"zh_TW", "zh_TW"}, {"zh_HK", "zh_TW"}, {"zh_CN", "zh"},
        {"ru_UA", "ru"}, {"en_GB", "en"}, {"pt_BR", "pt_BR"}, {"pt_PT", "pt"}, {"nb_NO", "no"}, {"nn_NO", "no"}};

    for (const QPair<const char *, const char *> &l : locales) {
        const int at = catalogForLocale(cats, QLocale(l.first));

        if (at < 0 || cats[at].iso != l.second) {
            std::printf("FAIL: locale %s gives \"%s\", not %s\n", l.first, at < 0 ? "none" : qPrintable(cats[at].iso), l.second);
            failures++;
        }
    }

    if (catalogForLocale(cats, QLocale("fr_FR")) != -1) {
        std::printf("FAIL: a locale with no catalog must give -1\n");
        failures++;
    }

    if (findCatalog(cats, "Extra") != -1 || listCatalogs(QStringList() << later.path()).size() != 1) {
        std::printf("FAIL: a later catalog folder added languages\n");
        failures++;
    }

    if (pickCatalog(cats, "Russian", QLocale("ja_JP")) != r || cats[pickCatalog(cats, "", QLocale("pt_BR"))].iso != "pt_BR"
            || cats[pickCatalog(cats, "Gone", QLocale("fr_FR"))].fileBase != "English" || pickCatalog({}, "", QLocale("fr_FR")) != -1) {
        std::printf("FAIL: pickCatalog\n");
        failures++;
    }

    tr.loadTranslation(engine);
    expectOutOfRangeEmpty("translated:");

    return failures != 0;
}
