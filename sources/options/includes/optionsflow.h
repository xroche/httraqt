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

#ifndef OPTIONSFLOW_H
#define OPTIONSFLOW_H

#include <QWidget>
#include <QString>
#include "ui_OptionsFlow.h"


class optionsFlow : public QWidget, private Ui::flowForm
{
        Q_OBJECT

    public:
        optionsFlow(QWidget* parent = 0, Qt::WFlags fl = 0);
        ~optionsFlow();
        /*$PUBLIC_FUNCTIONS$*/
//         void setFlowToGUI();
//         void getFlowFromGUI();
//     void translate();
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

    protected slots:
        /*$PROTECTED_SLOTS$*/

};

#endif

