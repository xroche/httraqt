/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2017 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; may be distributed and/or modified under the  *
 * terms of the GNU General Public License version 3 as published by the   *
 * Free Software Foundation and appearing in the file LICENSE_GPLv3        *
 * included in the packaging of this file.                                 *
 *                                                                         *
 * This program is distributed in the hope that it will be useful,         *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of          *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           *
 * GNU General Public License for more details.                            *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/


#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QWidget>
#include "includes/httraqt.h"
#include "includes/InsertUrlDialog.h"
#include "includes/OptionsTab.h"
#include "includes/urllogin.h"
#include "includes/fitscreen.h"
#include "includes/mnemonic.h"


InsertUrlDialog::InsertUrlDialog(QWidget *parent)
    : QDialog(parent)
{
    setupUi(this);

    this->mainWindow = static_cast<HTTraQt*>(parent);
    label1 = buttonBox->button(QDialogButtonBox::Ok);
    label1->setObjectName("label1");
    label2 = buttonBox->button(QDialogButtonBox::Cancel);
    label2->setObjectName("label2");

    connect(label2, &QPushButton::clicked, this, &InsertUrlDialog::close);
    connect(label1, &QPushButton::clicked, this, &InsertUrlDialog::onOk);
    connect(label1234, &QLineEdit::textEdited, this, [this] {
        labelError->hide();
        label1234->setAccessibleDescription(QString());
    });

    translateDialog();
    fitWindow(this);
}


void InsertUrlDialog::translateDialog()
{
    // The title copies the opening button.
    setWindowTitle(withoutEllipsis(QString(translate(_ADD_URL)).remove('&')));
    label1223->setText(translate(_URLADR));
    groupBox->setTitle(translate(_AUTH));
    // The catalog keys have no colon, because WebHTTrack adds its own.
    label1226->setText(translate(_LOGIN) + ":");
    label1227->setText(translate(_PASS) + ":");
    label2->setText(translate(_CANCEL));
    label1->setText(translate(_OK));
    label1234->setToolTip(translate(_URL_ADDR_TIP));
    label1233->setToolTip(translate(_LOGIN_TIP));
    label1232->setToolTip(translate(_PASS_TIP));
    giveMnemonics({this});
}


void InsertUrlDialog::onOk()
{
    m_urllogin = label1233->text();
    m_urlpass = label1232->text();
    m_urladr = label1234->text();

    // The label already shows "http://", so drop a typed copy.
    if (m_urladr.startsWith("http://")) {
        m_urladr = m_urladr.mid(7);
    }

    m_url.clear();

    if (!m_urladr.trimmed().isEmpty()) {
        m_url = OptionsTab::getAndTestUrlString(urlWithLogin(m_urllogin, m_urlpass, m_urladr));

        // A wrong address keeps the dialog open, so the typed text is not lost.
        if (m_url.isEmpty()) {
            labelError->setText(QString(translate(_NOT_URL)).arg(m_urladr.trimmed()));
            labelError->show();
            // Screen readers can read it from the field.
            label1234->setAccessibleDescription(labelError->text());
            label1234->setFocus();
            label1234->selectAll();
            return;
        }
    }

    accept();
}




