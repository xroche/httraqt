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

#ifndef MAINOPTIONS_H
#define MAINOPTIONS_H

#include <QString>
#include <QWidget>
// #include "httraq.h"
#include "ui_OptionsTab.h"

// class httraq;

class OptionsTab: public QWidget, public Ui_OptionsTab
{
        Q_OBJECT
    public:
        OptionsTab(QWidget *parent = 0);
        bool testIt();
        void translate();

    private slots:
        void onSetOptions();
        void onURLList();
        void showHelp();
        void onAddURL();
        QString getAndTestUrlString(const QString st);

    public:
//         httraq* mainWidget;
        QString guiText[10];
        QString comb01;
        QStringList hl01;

//     public:
//         httraq* mainWidget;
};

#endif
