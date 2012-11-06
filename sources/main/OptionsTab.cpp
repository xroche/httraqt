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
// #include <iostream.h>

#include "./includes/httraq.h"
#include "./includes/OptionsTab.h"
#include "../options/includes/OptionsDialog.h"
#include "./includes/InsertUrlDialog.h"

class InsertUrlDialog;

extern httraq* mainWidget;

OptionsTab::OptionsTab(QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);

//     mainWidget = (httraq*) parent->parent();

    comb01 = "Download web site(s)\nDownload web site(s) + questions\n"
             "Get individual files\nDownload all sites in pages (multiple mirror)\n"
             "Test links in pages (bookmark test)\n* Continue interrupted download\n"
             "* Update existing download";

    QString tlist = comb01;
    QStringList lCombo = tlist.split("\n");
    label07->insertItems(0, lCombo);

    guiText[0] = label01->text();
    guiText[1] = label02->text();
    guiText[2] = label03->text();
    guiText[3] = label04->text();
    guiText[4] = label05->text();
    guiText[5] = label06->text();

    //help text for the label10
    hl01  << "- Mirroring Mode -\n\nEnter address(es) in URL box"
          << "- Interactive Wizard Mode (questions) -\n\nEnter address(es) in URL box"
          << "- File Download Mode -\n\nEnter file address(es) in URL box"
          << "- Links List Mode -\n\nUse URL box to enter address(es) of page(s) containing links to mirror"
          << "- Link Testing Mode -\n\nEnter Web address(es) with links to test in URL box"
          << "- Update Mode -\n\nVerify address(es) in URL box, check parameters if necessary then click on 'NEXT' button"
          << "- Resume Mode (Interrupted Operation) -\n\nVerify address(es) in URL box, check parameters if necessary then click on 'NEXT' button";

    label07->setCurrentIndex(0);
    label03_2->setText(hl01.at(0));

    connect(label01, SIGNAL(clicked()), this, SLOT(onSetOptions()));
    connect(label04, SIGNAL(clicked()), this, SLOT(onAddURL()));
    connect(label12, SIGNAL(clicked()), this, SLOT(onURLList()));
    connect(label07, SIGNAL(activated(int)), this, SLOT(showHelp()));
}

QString OptionsTab::getAndTestUrlString(const QString st)
{
    QString tested;
    tested = st;
    return tested;
}

void OptionsTab::translate()
{
    QString tlist = translateString(comb01);
    QStringList lCombo = tlist.split("\n");
    label07->clear();
    label07->insertItems(0, lCombo);

    label01->setText(translateString(guiText[0]));
    label02->setText(translateString(guiText[1]));
    label03->setText(translateString(guiText[2]));
    label04->setText(translateString(guiText[3]));
    label05->setText(translateString(guiText[4]));
    label06->setText(translateString(guiText[5]));

    showHelp();
}

void OptionsTab::onAddURL()
{
    InsertUrlDialog* dUrl = new InsertUrlDialog();
    dUrl->translate();
    dUrl->exec();

    QString urlString;

//   dUrl->m_urladr.remove ( "http://" );

    if (dUrl->m_urllogin.length() == 0) {
        urlString = dUrl->m_urladr;
    } else {
        urlString = dUrl->m_urllogin + ":" + dUrl->m_urlpass + "@" + dUrl->m_urladr;
    }

    urlString = getAndTestUrlString(urlString);
    urlString += "\n";

//   qDebug() << urlString;
    if (urlString.length() > 0) {
        QString st = textEdit->toPlainText()/*->text()*/;
        st = st + urlString;

        textEdit->setText(st);
    }

    delete dUrl;
}

void OptionsTab::showHelp()
{
    int pos = label07->currentIndex();
    QString origHelpText = hl01.at(pos);
    QString translated = (translateString(origHelpText));
    label03_2->setText(translated);
}

void OptionsTab::onURLList()
{
    QString str = translateString("URL list (.txt)");
    QString name = QFileDialog::getOpenFileName(this, tr("Open File"), mainWidget->currentWorkDir, str);

    if (name == "" || name == "/" || name == "\\") {
        return;
    }

    QFile fileName(name);

    if (!fileName.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }

    QString st = "";

    textEdit->clear();
    label1286->setText("");

    label1286->setText(name);

    QTextStream in(&fileName);
    in.setCodec("UTF-8");

    while (!in.atEnd()) {
        QString line = in.readLine();
        line = getAndTestUrlString(line);

        if (line.length() > 0) {
            st = st + line + "\n";
        }
    }

    fileName.close();

    textEdit->setText(st);
}

void OptionsTab::onSetOptions()
{
    OptionsDialog *oDia = new OptionsDialog();
//     oDia->translate();

    oDia->exec();
//     qDebug() << "closed";
}


bool OptionsTab::testIt()
{
    QString listOfUrls;
    QStringList urls;
    bool found = FALSE;

    listOfUrls = textEdit->toPlainText()/*.text()*/;
    urls = listOfUrls.split("\n");

    for (QStringList::Iterator i = urls.begin(); i != urls.end(); i++) {
        QString result;
        result = getAndTestUrlString(*i);

        if (result.length() > 0) {
            found = TRUE;
            break;
        }
    }

    return (found);
}



