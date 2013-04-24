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


#include "./includes/optionsrulez.h"
#include "./includes/OptionsDialog.h"
#include "../main/includes/httraqt.h"

extern HTTraQt* mainWidget;


optionsRulez::optionsRulez(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::rulezForm()
{
    setupUi(this);

    parentDialog = (OptionsDialog*)parent;

    QString t = translateString(LISTDEF_1);
    QStringList sl = t.split("\n");
    comboBox2008->addItems(sl);

    QString ext = "+*.odt +*.tex +*.pdf +*.doc +*.docx +*.rtf +*.txt";
    docExt = ext.split(" ");
    ext = "+*.gif +*.jpg +*.png +*.jpeg +*.ico +*.tif +*.bmp";
    imagExt = ext.split(" ");
    ext = "+*.zip +*.tar +*.tgz +*.gz +*.rar +*.z +*.exe +*.7z";
    arcExt = ext.split(" ");
    ext = "+*.mov +*.mpg +*.mpeg +*.avi +*.asf +*.mp3 +*.mp2 +*.rm +*.wav +*.vob +*.mkv +*.qt +*.swf +*.vid +*.ac3 +*.wma +*.wmv";
    multExt = ext.split(" ");
    //     setScanRulezToGUI();

    connect(label1021_3, SIGNAL(clicked()), this, SLOT(onPictInc()));
    connect(label1022_2, SIGNAL(clicked()), this, SLOT(onArcInc()));
    connect(label1023, SIGNAL(clicked()), this, SLOT(onMediaInc()));
    connect(label1023_2, SIGNAL(clicked()), this, SLOT(onDocInc()));
    connect(label1094, SIGNAL(clicked()), this, SLOT(onIncludedLinks()));
    connect(label1093, SIGNAL(clicked()), this, SLOT(onExcludedLinks()));

    connect(scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

    opts = &((OptionsDialog*)(parentDialog))->_tabTextInfos;

    initTextPoints();
}


optionsRulez::~optionsRulez()
{
}


void optionsRulez::initTextPoints()
{
    *opts << (trWidgets) {
        label1197_2, _USE_WILDCARDS, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        textLabel1, _CRITERION, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        textLabel2, _STRING, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        label1198, _TIP_GIF, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        scanList, "", _CARD_FILTER, TEXTEDIT, TEXT, ""
    };
    *opts << (trWidgets) {
        groupAddScan, _ADD_SCAN_RULE, "", GROUPBOX, NOTYPE, 0
    };
    *opts << (trWidgets) {
        label1023_2, "Documents", "", CHECKBOX, TEXT, 0
    };
    *opts << (trWidgets) {
        label1022_2, "Archives", "", CHECKBOX, TEXT, 0
    };
    *opts << (trWidgets) {
        label1021_3, "Images", "", CHECKBOX, TEXT, 0
    };
    *opts << (trWidgets) {
        label1023, "Multimedia", "", CHECKBOX, TEXT, 0
    };
}


void optionsRulez::setScanRulezToGUI()
{
    QString st;
    disconnect(scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));
    st = scanList->toPlainText();

    // set the widgets
    detectPictInc(st);
    detectDocInc(st);
    detectMediaInc(st);
    detectArcInc(st);
    connect(scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));
}


void optionsRulez::detectPictInc(const QString &st)
{
    QString editString = scanList->toPlainText();

    for (QStringList::Iterator i = imagExt.begin(); i != imagExt.end(); i++) {
        if (st.indexOf((*i)) < 0) {
            return;
        }
    }

    disconnect(label1021_3, SIGNAL(clicked()), this, SLOT(onPictInc()));
    label1021_3->setChecked(true);
    connect(label1021_3, SIGNAL(clicked()), this, SLOT(onPictInc()));
}


void optionsRulez::onPictInc()
{
    QString editString = scanList->toPlainText();

    if (label1021_3->isChecked() == true) {
        for (QStringList::Iterator i = imagExt.begin(); i != imagExt.end(); i++) {
            if (editString.contains(*i) == false) {
                editString = (*i) + " " + editString;
            }
        }
    } else {
        for (QStringList::Iterator i = imagExt.begin(); i != imagExt.end(); i++) {
            if (editString.contains(*i) == true) {
                editString.remove(((*i) + " "));
            }
        }
    }

    scanList->setText(editString);
}


void optionsRulez::detectDocInc(const QString &st)
{
    QString editString = scanList->toPlainText();

    for (QStringList::Iterator i = docExt.begin(); i != docExt.end(); i++) {
        if (st.indexOf((*i)) < 0) {
            return;
        }
    }

    disconnect(label1023_2, SIGNAL(clicked()), this, SLOT(onDocInc()));
    label1023_2->setChecked(true);
    connect(label1023_2, SIGNAL(clicked()), this, SLOT(onDocInc()));
}


void optionsRulez::onDocInc()
{
    QString editString = scanList->toPlainText();

    if (label1023_2->isChecked() == true) {
        for (QStringList::Iterator i = docExt.begin(); i != docExt.end(); i++) {
            if (editString.contains(*i) == false) {
                editString = (*i) + " " + editString;
            }
        }

    } else {
        for (QStringList::Iterator i = docExt.begin(); i != docExt.end(); i++) {
            if (editString.contains(*i) == true) {
                editString.remove(((*i) + " "));
            }
        }
    }

    scanList->setText(editString);
}


void optionsRulez::detectArcInc(const QString &st)
{
    QString editString = scanList->toPlainText();

    for (QStringList::Iterator i = arcExt.begin(); i != arcExt.end(); i++) {
        if (st.indexOf((*i)) < 0) {
            return;
        }
    }

    disconnect(label1022_2, SIGNAL(clicked()), this, SLOT(onArcInc()));
    label1022_2->setChecked(true);
    connect(label1022_2, SIGNAL(clicked()), this, SLOT(onArcInc()));
}


void optionsRulez::onArcInc()
{
    QString editString = scanList->toPlainText();

    if (label1022_2->isChecked() == true) {
        for (QStringList::Iterator i = arcExt.begin(); i != arcExt.end(); i++) {
            if (editString.contains(*i) == false) {
                editString = (*i) + " " + editString;
            }
        }
    } else {
        for (QStringList::Iterator i = arcExt.begin(); i != arcExt.end(); i++) {
            if (editString.contains(*i) == true) {
                editString.remove(((*i) + " "));
            }
        }
    }

    scanList->setText(editString);
}


void optionsRulez::detectMediaInc(const QString &st)
{
    QString editString = scanList->toPlainText();


    for (QStringList::Iterator i = multExt.begin(); i != multExt.end(); i++) {
        if (st.indexOf((*i)) < 0) {
            return;
        }
    }

    disconnect(label1023, SIGNAL(clicked()), this, SLOT(onMediaInc()));
    label1023->setChecked(true);
    connect(label1023, SIGNAL(clicked()), this, SLOT(onMediaInc()));
}


void optionsRulez::onMediaInc()
{
    QString editString = scanList->toPlainText();

    if (label1023->isChecked() == true) {
        for (QStringList::Iterator i = multExt.begin(); i != multExt.end(); i++) {
            if (editString.contains(*i) == false) {
                editString = (*i) + " " + editString;
            }
        }

    } else {
        for (QStringList::Iterator i = multExt.begin(); i != multExt.end(); i++) {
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

    disconnect(scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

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

    editor = scanList->toPlainText();

    if (editor.contains("+" + act + " ") == true) {
        editor.remove("+" + act + " ");
    }

    if (editor.contains("-" + act + " ") == true) {
        editor.remove("-" + act + " ");
    }

    editor = "-" + act + + " " + editor;

    scanList->setText(editor);

    connect(scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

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

    disconnect(scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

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

    editor = scanList->toPlainText();

    if (editor.contains("+" + act + " ") == true) {
        editor.remove("+" + act + " ");
    }

    if (editor.contains("-" + act + " ") == true) {
        editor.remove("-" + act + " ");
    }

    editor = "+" + act + + " " + editor;

    scanList->setText(editor);

    connect(scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));

    lineEdit356->setText("");
}

/*$SPECIALIZATION$*/


