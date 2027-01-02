// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche
#include <cstdio>
#include <QApplication>
#include <QCheckBox>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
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

// Returns @p lettered without its "(&X)", as macOS shows no Alt letter.
static QString cjk(const QString &lettered)
{
#ifdef Q_OS_MACOS
    return QString(lettered).remove(QRegularExpression("\\(&[A-Z]\\)"));
#else
    return lettered;
#endif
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
    expect(withMnemonics({{"文件", QChar()}, {"ファイル", QChar()}, {"Файл", QChar()}, {"Αρχείο", QChar()}}), {cjk("文件(&A)"), cjk("ファイル(&B)"), "&Файл", "&Αρχείο"},
           "Chinese and Japanese get (&X), Cyrillic and Greek get a letter of their own");
    expect(withMnemonics({{"ıa", QChar()}, {"ia", QChar()}}), {"&ıa", "i&a"}, "a dotless i and an i are one Alt key");
    expect(withMnemonics({{"α", QChar()}, {"ας", QChar()}, {"ασ", QChar()}}), {"&α", "α&ς", "ασ"}, "the two Greek small sigmas are one Alt key");
    expect(withMnemonics({{"Save & exit", QChar()}, {"&& more", QChar()}}), {"&Save && exit", "&& &more"}, "an '&' before no letter shows");
    expect(withMnemonics({{"文件", 'F'}, {"编辑", 'F'}, {"保存...", 'S'}, {"语言：", 'L'}, {"工具栏(&T)", 'T'}, {"帮助", 'T'}, {"打开…", 'O'}, {"过滤 :", 'R'}}),
           {cjk("文件(&F)"), cjk("编辑(&A)"), cjk("保存(&S)..."), cjk("语言(&L)："), "工具栏(&T)", cjk("帮助(&B)"), cjk("打开(&O)…"), cjk("过滤(&R) :")},
           "a Chinese text gets (&X) before its colon or ellipsis, and a taken letter moves to a free one");
    expect(withMnemonics({{"文件", 'F'}, {"Fichier", 'F'}}), {cjk("文件(&A)"), "&Fichier"}, "a cased text chooses first, so a Chinese text takes a free letter");
    expect(withMnemonics({{"&语言:", 'L'}}), {cjk("语言(&L):")}, "an '&' before a Chinese letter is dropped");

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
    catalog.write("LANGUAGE_NAME\r\nTest\r\nYes\r\n是\r\nNo\r\n否\r\n&Language\r\n&语言\r\nCancel\r\nAbbrechen\r\n");
    catalog.close();
    cTranslator tr;
    tr.loadTranslation(catalog.fileName());
    QWidget chinese;
    QPushButton yes(cTranslator::translate(_YES), &chinese);
    QPushButton no(cTranslator::translate(_NO), &chinese);
    QLabel language(cTranslator::translate(_LANGUAGE) + ":", &chinese);
    QPushButton unknown("未", &chinese);
    QPushButton cancel(cTranslator::translate(_CANCEL), &chinese);
    language.setBuddy(new QLineEdit(&chinese));
    giveMnemonics({&chinese});
    expect({yes.text(), no.text(), language.text(), unknown.text(), cancel.text()},
           {cjk("是(&Y)"), cjk("否(&N)"), cjk("语言(&L):"), cjk("未(&B)"), "&Abbrechen"},
           "a Chinese text takes its English text's letter, a German one its own first letter");
    expect(withMnemonics({{cTranslator::translate(_YES), QChar()}, {cTranslator::translate(_NO), QChar()}}), {cjk("是(&Y)"), cjk("否(&N)")},
           "a Chinese menu item takes its English text's letter");
    giveMnemonics({&chinese});
    forgetMnemonics(&chinese);
    expect({yes.text(), language.text()}, {"是", "&语言:"}, "forgetting gives back the texts without (&X)");

    std::printf("mnemonic: %s\n", failures ? "FAIL" : "all checks passed");
    return failures != 0;
}
