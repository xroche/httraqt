/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012 by Eduard Kalinowski                                 *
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

#include <QtGui>

#include "./includes/httraq.h"
#include "./includes/BuildStringDialog.h"

// #include <iostream.h>

extern httraq* mainWidget;


BuildStringDialog::BuildStringDialog(QWidget *parent)
    : QDialog(parent)
{
    setupUi(this);

//     mainWidget = (httraq*) parent->parent();

    guiText[0] = "%n\tName of file without file type (ex: image)\n%N\tName of file including file type (ex: image.gif)\n%t\tFile type only (ex: gif)\n%p\tPath [without ending /] (ex: /someimages)\n%h\tHost name (ex: www.someweb.com)\n%M\tMD5 URL (128 bits, 32 ascii bytes)\n%Q\tMD5 query string (128 bits, 32 ascii bytes)\n%q\tMD5 small query string (16 bits, 4 ascii bytes)\n\n%s?\tShort name (ex: %sN)";

    guiText[1] = "Example:\t%h%p/%n%q.%t\n-&gt;\t\tc:\\mirror\\www.someweb.com\\someimages\\image.gif";

    connect(okButton, SIGNAL(clicked()), this, SLOT(onOk()));
    connect(pushButton, SIGNAL(clicked()), this, SLOT(reject()));
}

void BuildStringDialog::onOk()
{
    QString st;
    st = lineEdit->text();
    mainWidget->SetProfile("BuildString", st);
//     mainWidget->SetProfileString(mainWidget->currentOptions, "BuildString", st);

    accept();
}


void BuildStringDialog::translate()
{
    QString st;
    label->setText(translateString(guiText[0]));
    label_2->setText(translateString(guiText[1]));
    mainWidget->GetProfile("BuildString", st);
//     mainWidget->GetProfileString(mainWidget->currentOptions, "BuildString", st, "%h%p/%n%q.%t");
    lineEdit->setText(st);
}






