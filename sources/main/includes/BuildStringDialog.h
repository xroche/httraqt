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

#ifndef BUILDSTRING_H
#define BUILDSTRING_H

#include "httraq.h"
#include "ui_BuildStringDialog.h"

class httraq;


class BuildStringDialog: public QDialog, public Ui_BuildStringDialog
{
        Q_OBJECT
    public:
        BuildStringDialog(QWidget *parent = 0);
        void translate();
    private slots:
        void onOk();
//     virtual void onLanguage();
    private:
        QString guiText[2];
//     QString t02;
// private:
//     virtual void nnHelpInfo2();
    public slots:
//   virtual void setlang(const QString* str);
//    public:
//         httraq* mainWidget;
};

#endif
