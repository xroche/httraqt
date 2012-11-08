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

#include "./includes/OptionsDialog.h"
#include "./includes/optionsmime.h"
#include "../main/includes/httraq.h"

optionsMime::optionsMime(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::mimeForm()
{
    setupUi(this);

    parentDialog = (QDialog*)parent->parent();
//     guiText[0] = "MIME Types";
//     guiText[1] = "Type/MIME associations";
//     guiText[2] = "File types:";
//     guiText[3] = "MIME identity:";
    QStringList htmlMime;
    htmlMime << "" << "text/html" << "text/text" << "image/gif" << "image/jpeg" << "image/png" << "application/x-zip" << "application/x-tar.gz" << "application/x-rar" << "application/x-mp3" << "application/x-mov" << "application/octet-stream";

    ident01->insertItems(0, htmlMime);
    ident02->insertItems(0, htmlMime);
    ident03->insertItems(0, htmlMime);
    ident04->insertItems(0, htmlMime);
    ident05->insertItems(0, htmlMime);
    ident06->insertItems(0, htmlMime);
    ident07->insertItems(0, htmlMime);
    ident08->insertItems(0, htmlMime);

    QString st;
    QStringList listeMime;
    listeMime << "" << "php" << "cgi" << "asp" << "php2" << "php3" << "php4" << "php5" << "jsp" << "pl" << "cfm" << "php,php3,asp" << "asp,exe" << "pl,cgi" << "php,php2,php3,php4,php5";

    mime01->insertItems(0, listeMime);
    mime02->insertItems(0, listeMime);
    mime03->insertItems(0, listeMime);
    mime04->insertItems(0, listeMime);
    mime05->insertItems(0, listeMime);
    mime06->insertItems(0, listeMime);
    mime07->insertItems(0, listeMime);
    mime08->insertItems(0, listeMime);

    initTextPoints();
}

optionsMime::~optionsMime()
{
}


void optionsMime::initTextPoints()
{
    ((OptionsDialog*)(parentDialog))->_tabTextInfos += {
        {groupBox_3, _MIME_ASSOC, "", GROUPBOX, NOTYPE, 0},
        { label1294, _FILE_TYPES, "", LABEL, NOTYPE, 0},
        { label1295, _MIME_ID, "", LABEL, NOTYPE, 0},
        { ident01, "", "MIMEDefsExt1", COMBOBOX, TEXT, ""},
        { ident02, "", "MIMEDefsExt2", COMBOBOX, TEXT, ""},
        { ident03, "", "MIMEDefsExt3", COMBOBOX, TEXT, ""},
        { ident04, "", "MIMEDefsExt4", COMBOBOX, TEXT, ""},
        { ident05, "", "MIMEDefsExt5", COMBOBOX, TEXT, ""},
        { ident06, "", "MIMEDefsExt6", COMBOBOX, TEXT, ""},
        { ident07, "", "MIMEDefsExt7", COMBOBOX, TEXT, ""},
        { ident08, "", "MIMEDefsExt8", COMBOBOX, TEXT, ""},
        { mime01, "", "MIMEDefsMime1", COMBOBOX, TEXT, ""},
        { mime02, "", "MIMEDefsMime2", COMBOBOX, TEXT, ""},
        { mime03, "", "MIMEDefsMime3", COMBOBOX, TEXT, ""},
        { mime04, "", "MIMEDefsMime4", COMBOBOX, TEXT, ""},
        { mime05, "", "MIMEDefsMime5", COMBOBOX, TEXT, ""},
        { mime06, "", "MIMEDefsMime6", COMBOBOX, TEXT, ""},
        { mime07, "", "MIMEDefsMime7", COMBOBOX, TEXT, ""},
        { mime08, "", "MIMEDefsMime8", COMBOBOX, TEXT, ""}
    };
}


/*$SPECIALIZATION$*/


