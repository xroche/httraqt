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

#ifndef ABOUT_H
#define ABOUT_H

#include "httraqt.h"
#include "ui_AboutDialog.h"


class HTTraQt;

#define HTTRACK_STR "https://www.httrack.com"
#define HTTRAQT_STR "https://github.com/xroche/httraqt"

class AboutDialog: public QDialog, public Ui::AboutDialog, public cTranslator
{
        Q_OBJECT
    public:
        AboutDialog(QWidget *parent = nullptr, Qt::WindowFlags fl = Qt::WindowType::Widget);

        QPushButton *pushButton; ///< Close

    protected:
        /// Enter on the focused banner opens the site, rather than closing the dialog.
        void keyPressEvent(QKeyEvent *event) override;

    private:
        void translateDialog();

    private:
        HTTraQt* mainWindow;
};

#endif
