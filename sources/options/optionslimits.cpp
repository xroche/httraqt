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

#include "includes/OptionsDialog.h"
#include "includes/optionslimits.h"
#include "../main/includes/httraqt.h"

optionsLimits::optionsLimits(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::limitsForm()
{
    setupUi(this);

    parentDialog = (OptionsDialog*)parent;

    QStringList maxTime;
    maxTime << "" << "120" << "900" << "1800" << "3600" << "7200";
    limitsForm::label1056->insertItems(0, maxTime);    // max time overall


    QStringList maxTransferRate;
    maxTransferRate << "" << "500" << "2000" << "5000" << "25000" << "50000" << "100000" << "250000";
    limitsForm::label1058->insertItems(0, maxTransferRate);   // max transfer rate

    QStringList connSec;
    connSec << "" << "1" << "2" << "4" << "8" << "16" << "32" << "64" << "128";
    limitsForm::label1059->insertItems(0, connSec);    // max connections/sec

    limitsForm::label1040->insertItems(0, connSec); // max depth

    QStringList extD;
    extD << "" << "0" << "1" << "2" << "4" << "8" << "16" << "32" << "64" << "128";
    limitsForm::label1041->insertItems(0, extD); // max links


    QStringList maxLinks;
    maxLinks << "" << "100000" << "200000" << "1000000" << "5000000";
    limitsForm::label1060->insertItems(0, maxLinks);    // max links

    opts = &((OptionsDialog*)(parentDialog))->_tabTextInfos;

    initTextPoints();
}


optionsLimits::~optionsLimits()
{
}


void optionsLimits::initTextPoints()
{

    *opts << (trWidgets) {
        limitsForm::label1141, _MAX_FROM_ROOT, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1143, _MAX_EXTERNAL, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1205, _MAX_SIZE_HTML, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1209_2, _MAX_SIZE_NHTML, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1206, _SIZE_LIMIT, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1210, _PAUSE_DOWN, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1207, _MAX_TIME, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1208, _MAX_RATE, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1211, _MAX_CONN_SEC, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1212, _MAX_LINKS, "", LABEL, NOTYPE, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1040, -1, "Depth", COMBOBOX, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1041, -1, "ExtDepth", COMBOBOX, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1056, -1, "MaxTime", COMBOBOX, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1058, -1, "MaxRate", COMBOBOX, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1059, -1, "MaxConn", COMBOBOX, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1060, -1, "MaxLinks", COMBOBOX, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1048_2, -1, "MaxHtml", EDITLINE, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1066, -1, "MaxOther", EDITLINE, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1050, -1, "MaxAll", EDITLINE, INTEGER, 0
    };
    *opts << (trWidgets) {
        limitsForm::label1051_2, -1, "MaxWait", EDITLINE, INTEGER, 0
    };
}


/*$SPECIALIZATION$*/


