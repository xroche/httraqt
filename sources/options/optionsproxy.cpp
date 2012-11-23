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
#include "./includes/optionsproxy.h"
#include "../main/includes/httraqt.h"

optionsProxy::optionsProxy(QWidget* parent, Qt::WFlags fl)
    : QWidget(parent, fl), Ui::proxyForm()
{
    setupUi(this);

    parentDialog = (QDialog*)parent->parent();

    initTextPoints();
}

optionsProxy::~optionsProxy()
{
}


void optionsProxy::initTextPoints()
{
    // in this case we dont need the std=c++0x option to activate
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1223, _PROX_ADDR, "", LABEL, NOTYPE, 0
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1224, _PRIM_SCAN, "", LABEL, NOTYPE, 0
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        groupBox_2, _PROX_PORT, "", GROUPBOX, NOTYPE, 0
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1223, _LOGIN, "", LABEL, NOTYPE, 0
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1224, _PROX_PORT, "", LABEL, NOTYPE, 0
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1227, _PASS, "", LABEL, NOTYPE, 0
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1274, _HIDE_PASS, "", CHECKBOX, NOTYPE, 0
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1021_4, _USE_PROXY, "UseHTTPProxyForFTP", CHECKBOX, BOOLEAN, 0
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1036_2, "", "Proxy", EDITLINE, TEXT, ""
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1222, "", "ProxyPort", EDITLINE, TEXT, ""
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1038_2, "", "ProxyLogin", EDITLINE, TEXT, ""
    };
    ((OptionsDialog*)(parentDialog))->_tabTextInfos << (trWidgets) {
        label1039, "", "ProxyPass", EDITLINE, TEXT, ""
    };
}



/*$SPECIALIZATION$*/


