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

#ifndef MAINOPTIONS_H
#define MAINOPTIONS_H

#include <QString>
#include <QWidget>

#include "httraqt.h"
#include "ui_OptionsTab.h"


class HTTraQt;

class OptionsTab: public QWidget, public Ui::OptionsTab, public cTranslator
{
        Q_OBJECT
    public:
        /// Shows the button if there is a backend, and enables it if a login can start. Otherwise its tooltip says why.
        void updateLoginButton();
        OptionsTab(QWidget *parent = nullptr, Qt::WindowFlags fl = Qt::WindowType::Widget);
        bool testIt();
        void translateTab();
        void updateLastAction();
        /// Returns the URL list file path with surrounding spaces removed, as it is stored and read.
        QString urlListFile() const;

    protected:
        void changeEvent(QEvent *event) override;

    private slots:
        void onSetOptions();
        void onURLList();
        void showHelp();
        /// Hides the empty-box message once the box or the list file changes.
        void hideUrlError();
        void onGetClipboard();
        void onAddURL();

    public:
        /// Returns @p st if QUrl accepts it, with or without http://, else an empty string.
        static QString getAndTestUrlString(const QString &st);
        int comb01;
        static int hl01[7];

    private:
        /// Appends @p urls to the URL box, one per line, starting on a new line.
        void appendUrls(const QStringList &urls);
        /// Opens the browser window for the address on the cursor's line.
        void browserLogin();
        bool loginOpen = false;  ///< a login window of the URL box is open
        /// Keeps one line of the URL box visible at the current font.
        void fitUrlBoxMinimum();
        HTTraQt* mainWindow;
        QPushButton *loginButton;
        /// Says why Next refused an empty address box.
        QLabel *labelUrlError = nullptr;
};

#endif
