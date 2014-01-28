/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2014 by Eduard Kalinowski                            *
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

#include "includes/httraqt.h"
#include "includes/ConfirmTab.h"

ConfirmTab::ConfirmTab(QWidget *parent, Qt::WindowFlags fl) : QWidget(parent, fl)
{
    setupUi(this);

    this->parent = static_cast<HTTraQt*>(parent);
    
    connect(radioSave, SIGNAL(toggled(bool)), this, SLOT(onRadio(bool)));
    connect(radioStart, SIGNAL(toggled(bool)), this, SLOT(onRadio(bool)));

#ifdef __WIN32__
    // code for win systems
    //     qDebug() << "WIN32";
    groupPCoff->setEnabled(false);
#endif


#ifdef __APPLE__
    groupPCoff->setEnabled(false);
#endif


#ifdef __linux__
    //     qDebug() << "LINUX";
    groupPCoff->setEnabled(true);
#endif // LINUX
}


void ConfirmTab::onRadio(bool b)
{
    QRadioButton* bu = (QRadioButton*) sender();
    
    disconnect(radioSave, SIGNAL(toggled(bool)), this, SLOT(onRadio(bool)));
    disconnect(radioStart, SIGNAL(toggled(bool)), this, SLOT(onRadio(bool)));
    
    if (bu == radioSave){
        bool ch = radioSave->isChecked();
        radioStart->setChecked(!ch);
    }
    if (bu == radioStart){
        bool ch = radioStart->isChecked();
        radioSave->setChecked(!ch);
    }
    
    connect(radioSave, SIGNAL(toggled(bool)), this, SLOT(onRadio(bool)));
    connect(radioStart, SIGNAL(toggled(bool)), this, SLOT(onRadio(bool)));
}


void ConfirmTab::translateTab()
{
    if (parent->programStyleSheet.length() > 0) {
        setStyleSheet(parent->programStyleSheet);
    }

    radioStart->setText(translate(_ADJ));
    radioShutdown->setText(translate(_SHUTD));
    radioHibernate->setText(translate(_HIBER));
    label05->setText(translate(_TR_SHED));
    radioSave->setText(translate(_SAV_SETTINGS));
    group02->setTitle(translate(_ON_HOLD));
    groupPCoff->setTitle(translate(_PC_OFF));
}



