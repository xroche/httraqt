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
#include "./includes/InsertUrlDialog.h"

extern httraq* mainWidget;

InsertUrlDialog::InsertUrlDialog(QWidget *parent)
    : QDialog(parent)
{
    setupUi(this);
    guiText[0] = groupBox->title();
    guiText[1] = label1226->text();
    guiText[2] = label1227->text();
    guiText[3] = label1228->text();
    guiText[4] = label3->text();
    guiText[5] = label2->text();
    guiText[6] = label1->text();
    guiText[7] = "Add this URL?\n";

    connect(label2, SIGNAL(clicked()), this, SLOT(close()));
    connect(label1, SIGNAL(clicked()), this, SLOT(onOk()));
    connect(label3, SIGNAL(clicked()), this, SLOT(onCaptureUrl()));
}

void InsertUrlDialog::translate()
{
    groupBox->setTitle(translateString(guiText[0]));
    label1226->setText(translateString(guiText[1]));
    label1227->setText(translateString(guiText[2]));
    label1228->setText(translateString(guiText[3]));
    label3->setText(translateString(guiText[4]));
    label2->setText(translateString(guiText[5]));
    label1->setText(translateString(guiText[6]));
}

void InsertUrlDialog::onOk()
{
    // data of 3 fields: url, user, passwort
    QString str = translateString(guiText[7]);

    if (QMessageBox::No == QMessageBox::question(this, "", str, translateString("Yes"), translateString("No"))) {
        m_urladr = "";
        m_urlpass = "";
        m_urllogin = "";
    } else {
        m_urllogin = label1233->text();
        m_urlpass = label1232->text();
        m_urladr = label1234->text();
        reject();
    }
}

void InsertUrlDialog::onCaptureUrl()
{
    QClipboard *clipboard = QApplication::clipboard();
    QString originalText = clipboard->text();

    label1234->setText(originalText);
//   delete clipboard;
}



