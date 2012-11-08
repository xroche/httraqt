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

#ifndef OPTIONSSPIDER_H
#define OPTIONSSPIDER_H

#include <QWidget>
#include <QString>
#include "ui_OptionsSpider.h"
#include "../../main/includes/httraq.h"


class optionsSpider : public QWidget, private Ui::spiderForm
{
        Q_OBJECT

    public:
        optionsSpider(QWidget* parent = 0, Qt::WFlags fl = 0);
        ~optionsSpider();
        /*$PUBLIC_FUNCTIONS$*/
//         void getSpiderFromGUI();
//         void setSpiderToGUI();
//     void translate();
        void initTextPoints();
//         void setGUILang(QDialog* par = 0) {
//             parentDialog = par;
//             initTextPoints();
//         };

    public slots:
        /*$PUBLIC_SLOTS$*/

    protected:
        /*$PROTECTED_FUNCTIONS$*/
        QDialog* parentDialog;
//     QString guiText[12];

    protected slots:
        /*$PROTECTED_SLOTS$*/

};

#endif

