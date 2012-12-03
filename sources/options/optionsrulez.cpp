/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012 by Eduard Kalinowski                                 *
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


#include "./includes/optionsrulez.h"
#include "./includes/OptionsDialog.h"
#include "../main/includes/httraqt.h"

extern HTTraQt* mainWidget;


optionsRulez::optionsRulez(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::rulezForm()
{
    setupUi(this);

    parentDialog = (QDialog*)parent->parent();

    QString t = translateString(LISTDEF_1);
    QStringList sl = t.split("\n");
    comboBox2008->addItems(sl);

    connect(label1021_3, SIGNAL(clicked()), this, SLOT(onPictInc()));
    connect(label1022_2, SIGNAL(clicked()), this, SLOT(onArcInc()));
    connect(label1023, SIGNAL(clicked()), this, SLOT(onMediaInc()));
    connect(label1094, SIGNAL(clicked()), this, SLOT(onIncludedLinks()));
    connect(label1093, SIGNAL(clicked()), this, SLOT(onExcludedLinks()));

    opts = &((OptionsDialog*)(parentDialog))->_tabTextInfos;

    initTextPoints();
}


optionsRulez::~optionsRulez()
{
}


void optionsRulez::initTextPoints()
{
#ifdef __CXX0X_MODE__
    *opts << {
        {label1197_2, _USE_WILDCARDS, "", LABEL, NOTYPE, 0},
        {textLabel1, _CRITERION, "", LABEL, NOTYPE, 0},
        {textLabel2, _STRING, "", LABEL, NOTYPE, 0},
        {label1198, _TIP_GIF, "", LABEL, NOTYPE, 0},
        {scanList, "", _CARD_FILTER, LABEL, TEXT, ""},
        {groupAddScan, _ADD_SCAN_RULE, "", GROUPBOX, NOTYPE, 0},
        {label1094, _INCL_LINKS, "", BUTTON, NOTYPE, 0},
        {label1093, _EXCL_LINKS, "", BUTTON, NOTYPE, 0}
    };
#else
    // in this case we dont need the std=c++0x option to activate
    *opts << (trWidgets) {
        label1197_2, _USE_WILDCARDS, "", LABEL, NOTYPE, 0
    }
    << (trWidgets) {
        textLabel1, _CRITERION, "", LABEL, NOTYPE, 0
    }
    << (trWidgets) {
        textLabel2, _STRING, "", LABEL, NOTYPE, 0
    }
    << (trWidgets) {
        label1198, _TIP_GIF, "", LABEL, NOTYPE, 0
    }
    << (trWidgets) {
        scanList, "", _CARD_FILTER, LABEL, TEXT, ""
    }
    << (trWidgets) {
        groupAddScan, _ADD_SCAN_RULE, "", GROUPBOX, NOTYPE, 0
    }
    << (trWidgets) {
        label1094, _INCL_LINKS, "", BUTTON, NOTYPE, 0
    }
    << (trWidgets) {
        label1093, _EXCL_LINKS, "", BUTTON, NOTYPE, 0
    };
#endif
}


void optionsRulez::setScanRulezToGUI()
{
    QString st;
    mainWidget->GetProfile(_CARD_FILTER, st);
    scanList->setText(st);
    // set the widgets
}

void optionsRulez::getScanRulezFromGUI()
{
    QString st;
    st = scanList->text();
    mainWidget->SetProfile(_CARD_FILTER, st);
}


void optionsRulez::onPictInc()
{
    QString editString = scanList->text();
    QString ext = "+*.gif +*.jpg +*.png +*.tif +*.bmp";
    QStringList lExt = ext.split(" ");

    if (label1021_3->isChecked() == TRUE) {
        for (QStringList::Iterator i = lExt.begin(); i != lExt.end(); i++) {
            if (editString.contains(*i) == false) {
                editString = (*i) + " " + editString;
            }
        }

    } else {
        for (QStringList::Iterator i = lExt.begin(); i != lExt.end(); i++) {
            if (editString.contains(*i) == true) {
                editString.remove(((*i) + " "));
            }
        }
    }

    scanList->setText(editString);
}

void optionsRulez::onArcInc()
{
    QString editString = scanList->text();
    QString ext = "+*.zip +*.tar +*.tgz +*.gz +*.rar +*.z +*.exe";
    QStringList lExt = ext.split(" ");

    if (label1022_2->isChecked() == TRUE) {
        for (QStringList::Iterator i = lExt.begin(); i != lExt.end(); i++) {
            if (editString.contains(*i) == false) {
                editString = (*i) + " " + editString;
            }
        }
    } else {
        for (QStringList::Iterator i = lExt.begin(); i != lExt.end(); i++) {
            if (editString.contains(*i) == true) {
                editString.remove(((*i) + " "));
            }
        }
    }

    scanList->setText(editString);
}

void optionsRulez::onMediaInc()
{
    QString editString = scanList->text();
    QString ext = "+*.mov +*.mpg +*.mpeg +*.avi +*.asf +*.mp3 +*.mp2 +*.rm +*.wav +*.vob +*.qt +*.vid +*.ac3 +*.wma +*.wmv";
    QStringList lExt = ext.split(" ");

    if (label1023->isChecked() == TRUE) {
        for (QStringList::Iterator i = lExt.begin(); i != lExt.end(); i++) {
            if (editString.contains(*i) == false) {
                editString = (*i) + " " + editString;
            }
        }

    } else {
        for (QStringList::Iterator i = lExt.begin(); i != lExt.end(); i++) {
            if (editString.contains(*i) == true) {
                editString.remove(((*i) + " "));
            }
        }
    }

    scanList->setText(editString);
}


void optionsRulez::onExcludedLinks()
{
    int action = comboBox2008->currentIndex();
    QString act;
    QString le = lineEdit356->text();

    if (le == "") {
        return;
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

    editor = scanList->text();

    if (editor.contains("+" + act + " ") == true) {
        editor.remove("+" + act + " ");
    }

    if (editor.contains("-" + act + " ") == true) {
        editor.remove("-" + act + " ");
    }

    editor = "-" + act + + " " + editor;

    scanList->setText(editor);

    lineEdit356->setText("");
}


void optionsRulez::onIncludedLinks()
{
    int action = comboBox2008->currentIndex();
    QString le = lineEdit356->text();
    QString act;

    if (le == "") {
        return;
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

    editor = scanList->text();

    if (editor.contains("+" + act + " ") == true) {
        editor.remove("+" + act + " ");
    }

    if (editor.contains("-" + act + " ") == true) {
        editor.remove("-" + act + " ");
    }

    editor = "+" + act + + " " + editor;

    scanList->setText(editor);

    lineEdit356->setText("");
}

/*$SPECIALIZATION$*/


