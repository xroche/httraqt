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

#include <QtGui>
#include "./includes/httraqt.h"
#include "./includes/InsertUrlDialog.h"

extern HTTraQt* mainWidget;

InsertUrlDialog::InsertUrlDialog(QWidget *parent)
    : QDialog(parent)
{
    setupUi(this);

    connect(label2, SIGNAL(clicked()), this, SLOT(close()));
    connect(label1, SIGNAL(clicked()), this, SLOT(onOk()));
    connect(label3, SIGNAL(clicked()), this, SLOT(onCaptureUrl()));

    translate();
}


void InsertUrlDialog::translate()
{
    groupBox->setTitle(translateString(_AUTH));
    label1226->setText(translateString(_LOGIN));
    label1227->setText(translateString(_PASS));
    label1228->setText(translateString("Get from the clipboard:"));
    label3->setText(translateString(_CAPTURL));
    label2->setText(translateString(_CANCEL));
    label1->setText(translateString(_OK));
}


void InsertUrlDialog::onOk()
{
    m_urllogin = label1233->text();
    m_urlpass = label1232->text();
    m_urladr = label1234->text();
    reject();
}


void InsertUrlDialog::onCaptureUrl()
{
    QClipboard *clipboard = QApplication::clipboard();
    QString originalText = clipboard->text();

    label1234->setText(originalText);
//   delete clipboard;
}



