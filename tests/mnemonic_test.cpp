// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche
#include <cstdio>
#include <QApplication>
#include <QCheckBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QFile>
#include <QTemporaryDir>
#include "mnemonic.h"
#include "translator.h"

static int failures = 0;

static void expect(const QStringList &got, const QStringList &want, const char *what)
{
    if (got != want) {
        std::printf("FAIL: %s: got [%s]\n", what, qPrintable(got.join("][")));
        failures++;
    }
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    expect(withMnemonics({{"File", 'F'}, {"Preferences", 'P'}, {"Mirror", 'M'}, {"Log", 'L'}, {"Window", 'W'}, {"Help", 'H'}}),
    {"&File", "&Preferences", "&Mirror", "&Log", "&Window", "&Help"}, "the English menu bar uses WinHTTrack's letters");
    expect(withMnemonics({{"New project", 'N'}, {"Exit", 'x'}}), {"&New project", "E&xit"}, "a preferred letter inside the text");
    expect(withMnemonics({{"Fichier", 'F'}, {"Préférences", 'P'}, {"Miroir", 'M'}, {"Journal", 'L'}, {"Fenêtre", 'W'}, {"Aide", 'H'}}),
    {"&Fichier", "&Préférences", "&Miroir", "Journa&l", "F&enêtre", "&Aide"}, "a text takes its letter anywhere, else its first free one");
    expect(withMnemonics({{"Save", 'S'}, {"Search", 'S'}}), {"&Save", "S&earch"}, "two texts never share a letter");
    expect(withMnemonics({{"Load", QChar()}, {"Log", 'L'}}), {"&Load", "L&og"}, "a null letter takes the first free letter");
    expect(withMnemonics({{"&Ouvrir...", 'O'}, {"Options", 'O'}}), {"&Ouvrir...", "O&ptions"}, "a catalog's own letter stays and is taken");
    expect(withMnemonics({{"Ouvrir", 'N'}, {"&Options", 'O'}}), {"O&uvrir", "&Options"}, "a catalog's letter is taken before earlier texts choose");
    expect(withMnemonics({{"R&&D", 'D'}}), {"R&&&D"}, "a literal && is not an Alt letter");
    expect(withMnemonics({{"Ab", QChar()}, {"A", QChar()}}), {"A&b", "&A"}, "a text moves to another letter, so a later one gets its only letter");
    expect(withMnemonics({{"&Ab", QChar()}, {"A", QChar()}}), {"&Ab", "A"}, "a catalog letter never moves");
    expect(withMnemonics({{"123", '1'}}), {"123"}, "a text without letters gets no Alt letter");
    expect(withMnemonics({{"文件", QChar()}, {"ファイル", QChar()}, {"Файл", QChar()}, {"Αρχείο", QChar()}}), {"文件(&A)", "ファイル(&B)", "&Файл", "&Αρχείο"},
           "Chinese and Japanese get no Alt letter, Cyrillic and Greek do");
    expect(withMnemonics({{"ıa", QChar()}, {"ia", QChar()}}), {"&ıa", "i&a"}, "a dotless i and an i are one Alt key");
    expect(withMnemonics({{"α", QChar()}, {"ας", QChar()}, {"ασ", QChar()}}), {"&α", "α&ς", "ασ"}, "the two Greek small sigmas are one Alt key");
    expect(withMnemonics({{"Save & exit", QChar()}, {"&& more", QChar()}}), {"&Save && exit", "&& &more"}, "an '&' before no letter shows");
    expect(withMnemonics({{"文件", 'F'}, {"编辑", 'F'}, {"保存...", 'S'}, {"语言：", 'L'}, {"工具栏(&T)", 'T'}, {"帮助", 'T'}}),
           {"文件(&F)", "编辑(&A)", "保存(&S)...", "语言(&L)：", "工具栏(&T)", "帮助(&B)"},
           "a Chinese text gets (&X) before its colon or ellipsis, and a taken letter moves to a free one");
    expect(withMnemonics({{"Fichier", 'F'}, {"文件", 'F'}}), {"&Fichier", "文件(&A)"}, "a cased text keeps its letter, so a Chinese text takes a free one");

    QWidget page;
    QPushButton ok("OK", &page);
    QCheckBox box("Options", &page);
    QLabel buddied("Name", &page);
    QLabel plain("Note", &page);
    QPushButton empty(&page);
    QGroupBox group("Group", &page);
    QPushButton find("Find", &page);
    buddied.setBuddy(new QLineEdit(&page));
    giveMnemonics({&page}, {"&File"});
    const QStringList once = {ok.text(), box.text(), buddied.text(), plain.text(), empty.text(), group.title(), find.text()};
    expect(once, {"&OK", "O&ptions", "&Name", "Note", "", "Group", "F&ind"},
           "buttons and buddied labels get letters, the menu's are not used, other labels and plain group boxes get none");
    giveMnemonics({&page}, {"&File"});
    expect({ok.text(), box.text(), buddied.text()}, {"&OK", "O&ptions", "&Name"}, "a second call adds no second '&'");
    box.setText("Name");
    group.setCheckable(true);
    giveMnemonics({&page}, {"&File"});
    expect({box.text(), buddied.text(), group.title()}, {"&Name", "N&ame", "&Group"}, "a new text gets its own letter");

    QWidget dialog;
    QPushButton next("Next", &dialog);
    giveMnemonics({&dialog});
    forgetMnemonics(&dialog);
    next.setText("&Next");
    giveMnemonics({&dialog}, {"&New"});
    expect({next.text()}, {"&Next"}, "a new catalog text equal to the old lettered one keeps its letter");
    QTemporaryDir dir;
    QFile catalog(dir.filePath("Chinese.txt"));
    expect({QString::number(catalog.open(QIODevice::WriteOnly))}, {"1"}, "write a catalog fixture");
    catalog.write("LANGUAGE_NAME\r\nTest\r\nYes\r\n\xe6\x98\xaf\r\nNo\r\n\xe5\x90\xa6\r\n&Language\r\n\xe8\xaf\xad\xe8\xa8\x80\r\n");
    catalog.close();
    cTranslator tr;
    tr.loadTranslation(catalog.fileName());
    QWidget chinese;
    QPushButton yes(cTranslator::translate(_YES), &chinese);
    QPushButton no(cTranslator::translate(_NO), &chinese);
    QLabel language(cTranslator::translate(_LANGUAGE) + ":", &chinese);
    QPushButton unknown(QString::fromUtf8("\xe6\x9c\xaa"), &chinese);
    language.setBuddy(new QLineEdit(&chinese));
    giveMnemonics({&chinese});
    expect({yes.text(), no.text(), language.text(), unknown.text()},
           {QString::fromUtf8("\xe6\x98\xaf(&Y)"), QString::fromUtf8("\xe5\x90\xa6(&N)"), QString::fromUtf8("\xe8\xaf\xad\xe8\xa8\x80(&L):"), QString::fromUtf8("\xe6\x9c\xaa(&A)")},
           "a Chinese text takes its English text's letter");
    giveMnemonics({&chinese});
    expect({yes.text()}, {QString::fromUtf8("\xe6\x98\xaf(&Y)")}, "a second call adds no second (&X)");

    std::printf("mnemonic: %s\n", failures ? "FAIL" : "all checks passed");
    return failures != 0;
}
