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

#ifndef OPTIONSLIMITS_H
#define OPTIONSLIMITS_H

#include <QWidget>
#include <QString>
#include "ui_OptionsLimits.h"
#include "../../main/includes/httraq.h"



class optionsLimits : public QWidget, private Ui::limitsForm
{
        Q_OBJECT

    public:
        optionsLimits(QWidget* parent = 0, Qt::WFlags fl = 0);
        ~optionsLimits();
        /*$PUBLIC_FUNCTIONS$*/
//         void setLimitsToGUI();
//         void getLimitsFromGUI();
        void initTextPoints();
//         void setGUILang(QDialog* par = 0) {
//             parentDialog = par;
//             initTextPoints();
//         };

    public slots:
        /*$PUBLIC_SLOTS$*/

    protected:
        void selectOnCombo(QComboBox& cb, QStringList& sl, QString vari);
    protected:
        /*$PROTECTED_FUNCTIONS$*/
        QDialog* parentDialog;
//     QString guiText[10];

    protected slots:
        /*$PROTECTED_SLOTS$*/

};

#endif

