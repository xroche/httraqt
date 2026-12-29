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

#ifndef INSERTURL_H
#define INSERTURL_H

#include "httraqt.h"
#include "ui_InsertUrlDialog.h"


class HTTraQt;

class InsertUrlDialog: public QDialog, public Ui::InsertUrlDialog, public cTranslator
{
        Q_OBJECT
    public:
        InsertUrlDialog(QWidget *parent = 0);

    public slots:
        void onOk();
        void translateDialog();

    public:
        QString m_urllogin;
        QString m_urlpass;
        QString m_urladr;
        /// The checked address with its login, or empty when the field was left empty.
        QString m_url;

    private:
        HTTraQt* mainWindow;
};

#endif
