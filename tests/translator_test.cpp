// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "httraqt.h"

int MessageBox::exec(void *, const QString &, const QString &, int)
{
    return 0;
}

static int failures = 0;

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

int main()
{
    if (cTranslator::translate(_PROG_NAME) != "HTTraQt" || cTranslator::translate(_BROWS_NAME) != "Browser name") {
        std::printf("FAIL: translate(_PROG_NAME) or translate(_BROWS_NAME) is wrong\n");
        failures++;
    }

    expectOutOfRangeEmpty("untranslated:");

    QTemporaryDir dir;
    auto write = [&dir](const char *name, const QByteArray &body) {
        QFile f(dir.filePath(name));
        f.open(QIODevice::WriteOnly);
        f.write(body);
        return f.fileName();
    };
    const QString utf = write("Test.utf", "LANGUAGE_NAME\nTest\nt999=Past the end\nt017=HTTP\\\\1.0 c:\\\\x\nt000=Translated\nt495=Nom du navigateur\nt001=Utf only\nt222=Arr\xc3\xaater HTTraQt ?\n");
    cTranslator tr;

    if (!tr.loadTranslation(QString(), utf) || cTranslator::translate(_PROG_NAME) != "Translated") {
        std::printf("FAIL: the test catalog did not load\n");
        failures++;
    }

    // WinHTTrack becomes HTTraQt. The first of a repeated key wins, and an untranslated pair lets the .utf fill in.
    const QString engine = write("Test.txt", "LANGUAGE_NAME\r\nTest\r\nBrowser name\r\nNavigateur\r\n"
                                 "Welcome to WinHTTrack!\r\nBienvenue dans WinHTTrack !\r\nBrowser name\r\nSecond\r\n"
                                 "C:\\\\My Web Sites\r\nC:\\\\Mes Sites Web\r\nStop WinHTTrack?\r\nStop WinHTTrack?\r\nAbout WinHTTrack Website Copier\r\nA propos de WINHTTrack\r\n"
                                 "TimeOut(s)\r\n \r\n"
                                 "* * MIRROR ERROR! * *\\r\\nHTTrack has detected that the current mirror is empty. If it was an update, the previous mirror has been restored.\\r\\nReason: the first page(s) either could not be found, or a connection problem occurred.\\r\\n=> Ensure that the website still exists, and/or check your proxy settings! <=\r\nVide\r\n");

    if (!tr.loadTranslation(engine, utf)) {
        std::printf("FAIL: the engine catalog did not load\n");
        failures++;
    }

    const QList<QPair<int, QString> > want = {{_BROWS_NAME, "Navigateur"}, {_G30, "Bienvenue dans HTTraQt !"}, {_MIRROR_ERR, "Vide"},
        {_PROG_NAME, "Translated"}, {_NR_CONN, "Utf only"},
        {17, "HTTP/1.0 " + QDir::homePath() + "/x"}, {_STOPPROG, "Arr\u00eater HTTraQt ?"}, {L_K2, "A propos de HTTraQt"}, {_WORKDIR, QDir::homePath() + "/Mes Sites Web"}, {_TIMEOUTS, "TimeOut(s)"}, {_MAX_RATE, "Maximum transfer rate"}};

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

    if (tr.loadTranslation(dir.filePath("none.txt"), dir.filePath("none.utf")) || cTranslator::translate(_BROWS_NAME) != "Browser name") {
        std::printf("FAIL: a missing catalog must leave English\n");
        failures++;
    }

    // A .utf joins the engine catalog with the same file name, or else adds a language.
    write("English.txt", "LANGUAGE_NAME\nEnglish\nLANGUAGE_ISO\nen\n");
    write("Russian.txt", "LANGUAGE_NAME\n\xd0\xa0\xd1\x83\xd1\x81\xd1\x81\xd0\xba\xd0\xb8\xd0\xb9\nLANGUAGE_ISO\nru\n");
    write("Chinese-BIG5.txt", "LANGUAGE_NAME\nTrad\nLANGUAGE_ISO\nzh_TW\n");
    write("Chinese-Simplified.txt", "LANGUAGE_NAME\nSimp\nLANGUAGE_ISO\nzh\n");
    write("Norsk.txt", "LANGUAGE_NAME\nNorsk\nLANGUAGE_ISO\nno\n");
    write("Portugues.txt", "LANGUAGE_NAME\nPortugues\nLANGUAGE_ISO\npt\n");
    write("Portugues-Brasil.txt", "LANGUAGE_NAME\nBrasil\nLANGUAGE_ISO\npt_BR\n");
    QTemporaryDir utfDir;
    QFile ru(utfDir.filePath("Russian.utf")), be(utfDir.filePath("Belarussian.utf"));
    ru.open(QIODevice::WriteOnly);
    ru.write("LANGUAGE_NAME\nRussian\nLANGUAGE_ISO\nru\n");
    ru.close();
    be.open(QIODevice::WriteOnly);
    be.write("LANGUAGE_NAME\nBelarussian\nLANGUAGE_ISO\nbe\n");
    be.close();
    QFile old(utfDir.filePath("OldChinese.utf"));
    old.open(QIODevice::WriteOnly);
    old.write("LANGUAGE_NAME\nOldChinese\nLANGUAGE_ISO\ncs\n");
    old.close();
    // Only the first folder that has catalogs counts.
    QTemporaryDir later;
    QFile extra(later.filePath("Extra.txt"));
    extra.open(QIODevice::WriteOnly);
    extra.write("LANGUAGE_NAME\nExtra\nLANGUAGE_ISO\nxx\n");
    extra.close();
    const QVector<LangCatalog> cats = listCatalogs(QStringList() << dir.filePath("empty") << dir.path() << later.path(), utfDir.path());
    const int r = findCatalog(cats, "Russian");

    if (r < 0 || cats[r].engineFile.isEmpty() || cats[r].utfFile.isEmpty() || cats[r].iso != "ru"
            || findCatalog(cats, cats[r].name) != r || findCatalog(cats, "russian") != r || findCatalog(cats, "Belarussian") < 0
            || !cats[findCatalog(cats, "Belarussian")].engineFile.isEmpty() || findCatalog(cats, "Klingon") != -1
            || findCatalog(cats, "OldChinese") < 0 || cats[findCatalog(cats, "OldChinese")].iso != "zh") {
        std::printf("FAIL: listCatalogs or findCatalog\n");
        failures++;
    }

    const QList<QPair<const char *, const char *> > locales = {{"zh_TW", "zh_TW"}, {"zh_HK", "zh_TW"}, {"zh_CN", "zh"},
        {"ru_UA", "ru"}, {"en_GB", "en"}, {"be_BY", "be"}, {"pt_BR", "pt_BR"}, {"pt_PT", "pt"}, {"nb_NO", "no"}, {"nn_NO", "no"}};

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

    QDir::setCurrent(utfDir.path()); // so an unguarded empty folder would list its .utf files

    if (findCatalog(cats, "Extra") != -1 || listCatalogs(QStringList() << later.path(), QString()).size() != 1) {
        std::printf("FAIL: a later folder or an empty .utf folder added languages\n");
        failures++;
    }

    if (pickCatalog(cats, "Russian", QLocale("ja_JP")) != r || cats[pickCatalog(cats, "", QLocale("pt_BR"))].iso != "pt_BR"
            || cats[pickCatalog(cats, "Gone", QLocale("fr_FR"))].fileBase != "English" || pickCatalog({}, "", QLocale("fr_FR")) != -1) {
        std::printf("FAIL: pickCatalog\n");
        failures++;
    }

    tr.loadTranslation(QString(), utf);
    expectOutOfRangeEmpty("translated:");

    return failures != 0;
}
