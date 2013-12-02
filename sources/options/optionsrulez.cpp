/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2013 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; you can redistribute it and/or                *
 * modify it under the terms of the GNU Lesser General Public              *
 * License as published by the Free Software Foundation; either            *
 * version 3 of the License, or (at your option) any later version.        *
 *                                                                         *
 * HTTraQt is distributed in the hope that it will be useful, but          *
 * WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.                    *
 *                                                                         *
 * See the GNU Lesser General Public License for more details.             *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include "includes/optionsrulez.h"
#include "includes/OptionsDialog.h"
#include "../main/includes/httraqt.h"


optionsRulez::optionsRulez(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::rulezForm()
{
    setupUi(this);

    parentDialog = (OptionsDialog*)parent;

    QString t = translateString(LISTDEF_1);
    QStringList sl = t.split("\n");
    rulezForm::comboBox2008->addItems(sl);

    ext[0] = "+*.odt +*.tex +*.pdf +*.doc +*.docx +*.rtf +*.txt +*.ps";
    ext[1] = "+*.gif +*.jpg +*.png +*.jpeg +*.ico +*.tif +*.bmp";
    ext[2] = "+*.zip +*.tar +*.tgz +*.gz +*.rar +*.z +*.exe +*.7z";
    ext[3] = "+*.mov +*.mpg +*.mpeg +*.avi +*.asf +*.mp3 +*.mp2 +*.rm +*.wav +*.vob +*.mkv +*.qt +*.swf +*.vid +*.ac3 +*.wma +*.wmv";

    chk[0] = rulezForm::label1023_2;
    chk[1] = rulezForm::label1021_3;
    chk[2] = rulezForm::label1022_2;
    chk[3] = rulezForm::label1023;

    //     setScanRulezToGUI();

    for (int i = 0; i < 4; i++) {
        connect(chk[i], SIGNAL(clicked()), this, SLOT(onInc()));
    }
   
    opts = &((OptionsDialog*)(parentDialog))->_tabTextInfos;
    
    initTextPoints();
    
    connect(rulezForm::label1094, SIGNAL(clicked()), this, SLOT(onIncludedLinks()));
    connect(rulezForm::label1093, SIGNAL(clicked()), this, SLOT(onExcludedLinks()));

    connect(rulezForm::scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));  
}


optionsRulez::~optionsRulez()
{
}


void optionsRulez::initTextPoints()
{
    *opts << (trWidgets) {
        rulezForm::label1197_2, _USE_WILDCARDS, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        rulezForm::textLabel1, _CRITERION, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        rulezForm::textLabel2, _STRING, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        rulezForm::label1198, _TIP_GIF, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        rulezForm::scanList, -1, engText[_CARD_FILTER], TEXTEDIT, TEXT, ""
    };
    *opts << (trWidgets) {
        rulezForm::groupAddScan, _ADD_SCAN_RULE, "", GROUPBOX, NOTYPE, 0
    };
    *opts << (trWidgets) {
        rulezForm::label1023_2, _DOCUMENTS, "", CHECKBOX, TEXT, 0
    };
    *opts << (trWidgets) {
        rulezForm::label1022_2, _ARCHIVES, "", CHECKBOX, TEXT, 0
    };
    *opts << (trWidgets) {
        rulezForm::label1021_3, _IMAGES, "", CHECKBOX, TEXT, 0
    };
    *opts << (trWidgets) {
        rulezForm::label1023, _MULTIMEDIA, "", CHECKBOX, TEXT, 0
    };
}


void optionsRulez::setScanRulezToGUI()
{
    QString st;
    disconnect(rulezForm::scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));
    st = rulezForm::scanList->toPlainText();

    // set the widgets
    for (int i = 0; i < 4; i++) {
        detectTypeInc(st, i);
    }

    connect(rulezForm::scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));
}


void optionsRulez::detectTypeInc(const QString &st, int i)
{
    QString editString = scanList->toPlainText();
    QStringList lst = ext[i].split(" ");

    for (QStringList::Iterator j = lst.begin(); j != lst.end(); j++) {
        if (st.indexOf((*j)) < 0) {
            return;
        }
    }

    disconnect(chk[i], SIGNAL(clicked()), this, SLOT(onInc()));
    chk[i]->setChecked(true);
    connect(chk[i], SIGNAL(clicked()), this, SLOT(onInc()));
}


void optionsRulez::onInc()
{
    QString editString = rulezForm::scanList->toPlainText();
    int pos = 0;

    for (; pos < 4; pos++) {
        if (sender() == chk[pos]) {
            break;
        }
    }

    QStringList lst = ext[pos].split(" ");

    if (chk[pos]->isChecked() == true) {
        for (QStringList::Iterator i = lst.begin(); i != lst.end(); i++) {
            if (editString.contains(*i) == false) {
                editString = (*i) + " " + editString;
            }
        }
    } else {
        for (QStringList::Iterator i = lst.begin(); i != lst.end(); i++) {
            if (editString.contains(*i) == true) {
                editString.remove(((*i) + " "));
            }
        }
    }

    rulezForm::scanList->setText(editString);
}


void optionsRulez::onExcludedLinks()
{
    int action = rulezForm::comboBox2008->currentIndex();
    QString act;
    QString le = rulezForm::lineEdit356->text();

    if (le == "") {
        return;
    }

    disconnect(rulezForm::scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

    if (le.indexOf("*.") >= 0) {
        le.remove("*.");
    }

    switch (action) {

        case 0://File names with extension
            act = "*." + le;
            break;

        case 1://File names containing
            act = "*/*" + le + "*";
            break;

        case 2://This file name
            act = "*/" + le;
            break;

        case 3://Folder names containing
            act = "*/*" + le + "*/*";
            break;

        case 4://This folder name
            act = "*/" + le + "/*";
            break;

        case 5://Links on this domain
            act = "*[name]." + le + "/*";
            break;

        case 6://Links on domains containing
            act = "*[name].*[name]" + le + "[name].*[name]/*";
            break;

        case 7://Links from this host
            act = le + "/*";
            break;

        case 8://Links containing
            act = "*" + le + "*";
            break;

        case 9://This link
            act = le;
            break;

        case 10://ALL LINKS
            act = "*";
            break;
    }

    QString editor;

    editor = rulezForm::scanList->toPlainText();

    if (editor.contains("+" + act + " ") == true) {
        editor.remove("+" + act + " ");
    }

    if (editor.contains("-" + act + " ") == true) {
        editor.remove("-" + act + " ");
    }

    editor = "-" + act + + " " + editor;

    rulezForm::scanList->setText(editor);

    connect(rulezForm::scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

    rulezForm::lineEdit356->setText("");
}


void optionsRulez::onIncludedLinks()
{
    int action = rulezForm::comboBox2008->currentIndex();
    QString le = rulezForm::lineEdit356->text();
    QString act;

    if (le == "") {
        return;
    }

    disconnect(rulezForm::scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

    if (le.indexOf("*.") >= 0) {
        le.remove("*.");
    }

    switch (action) {

        case 0://File names with extension
            act = "*." + le;
            break;

        case 1://File names containing
            act = "*/*" + le + "*";
            break;

        case 2://This file name
            act = "*/" + le;
            break;

        case 3://Folder names containing
            act = "*/*" + le + "*/*";
            break;

        case 4://This folder name
            act = "*/" + le + "/*";
            break;

        case 5://Links on this domain
            act = "*[name]." + le + "/*";
            break;

        case 6://Links on domains containing
            act = "*[name].*[name]" + le + "[name].*[name]/*";
            break;

        case 7://Links from this host
            act = le + "/*";
            break;

        case 8://Links containing
            act = "*" + le + "*";
            break;

        case 9://This link
            act = le;
            break;

        case 10://ALL LINKS
            act = "*";
            break;
    }

    QString editor;

    editor = rulezForm::scanList->toPlainText();

    if (editor.contains("+" + act + " ") == true) {
        editor.remove("+" + act + " ");
    }

    if (editor.contains("-" + act + " ") == true) {
        editor.remove("-" + act + " ");
    }

    editor = "+" + act + + " " + editor;

    rulezForm::scanList->setText(editor);

    connect(rulezForm::scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

    rulezForm::lineEdit356->setText("");
}

/*$SPECIALIZATION$*/


