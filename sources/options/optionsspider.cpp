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

#include "includes/OptionsDialog.h"
#include "includes/optionsspider.h"
#include "../main/includes/httraqt.h"
#include "includes/onewordfield.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>

optionsSpider::optionsSpider(QWidget* parent, Qt::WindowFlags fl)
    : OptionsPage(parent, fl), Ui::spiderForm()
{
    setupUi(this);

    spiderForm::label1238->addItems(cTranslator::translatedList(LISTDEF_7));
    spiderForm::label1033_2->addItems(cTranslator::translatedList(LISTDEF_8));

    initTextPoints();

    spiderForm::checkSitemap->setToolTip(this->dialog->translate(_SITEMAP_TIP));
    spiderForm::editSitemapUrl->setToolTip(this->dialog->translate(_SITEMAP_URL_TIP));
    setOneWordField(*spiderForm::editSitemapUrl, HTS_URLMAXSIZE - 1);
    spiderForm::editHostAlias->setToolTip(this->dialog->translate(_HOST_ALIAS_TIP));
    capLines(spiderForm::editHostAlias, 3);
    // The form layout would shrink it below three lines on a crowded page.
    spiderForm::editHostAlias->setMinimumHeight(spiderForm::editHostAlias->maximumHeight());
    spiderForm::editCookiesFile->setToolTip(this->dialog->translate(_COOKIES_FILE_TIP));
    spiderForm::label1237->setToolTip(this->dialog->translate(_COOKIES_TIP));
    spiderForm::label1238->setToolTip(this->dialog->translate(_CHECK_TYPE_TIP));
    spiderForm::label1239->setToolTip(this->dialog->translate(_JAVA_TIP));
    spiderForm::label1240->setToolTip(this->dialog->translate(_HTTP10_TIP));
    spiderForm::label1241->setToolTip(this->dialog->translate(_SERVER_BUGS_TIP));
    spiderForm::label1242->setToolTip(this->dialog->translate(_RETRANSFERS_TIP));
    spiderForm::label1243->setToolTip(this->dialog->translate(_SIMILAR_URLS_TIP));
    spiderForm::label1033_2->setToolTip(this->dialog->translate(_ROBOTS_TIP));
    spiderForm::browseCookiesFile->setToolTip(this->dialog->translate(_BROWSE_COOKIES_TIP));
    spiderForm::browseCookiesFile->setAccessibleName(this->dialog->translate(_BROWSE_COOKIES_TIP));
    connect(spiderForm::browseCookiesFile, &QToolButton::clicked, this, &optionsSpider::browseCookiesFile);
    connect(spiderForm::checkSitemap, &QCheckBox::toggled, this, &optionsSpider::sitemapToggled);
    sitemapToggled(spiderForm::checkSitemap->isChecked());
}


// The engine ignores the address without the sitemap box.
void optionsSpider::sitemapToggled(bool on)
{
    spiderForm::labelSitemapUrl->setEnabled(on);
    spiderForm::editSitemapUrl->setEnabled(on);
}

void optionsSpider::browseCookiesFile()
{
    const QString current = spiderForm::editCookiesFile->text().trimmed();
    const QString dir = current.isEmpty() ? QDir::homePath() : QFileInfo(current).absolutePath();
    // WinHTTrack does not translate these filter names either.
    const QString name = QFileDialog::getOpenFileName(this, this->dialog->translate(_OPENFILE), dir, "Cookies file (cookies.txt *.txt);;All files (*)");

    if (!name.isEmpty()) {
        spiderForm::editCookiesFile->setText(QDir::toNativeSeparators(name));
    }
}


void optionsSpider::initTextPoints()
{
    *opts << trWidgets {
        spiderForm::groupFindingLinks, _GROUP_FINDING_LINKS, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        spiderForm::groupCookies, _GROUP_COOKIES, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        spiderForm::groupSpiderRequests, _GROUP_REQUESTS, "", GROUPBOX, 0
    };
    *opts << trWidgets {
        spiderForm::label1245, _CHECK_DOC_TYPE, "", LABEL,  0
    };
    *opts << trWidgets {
        spiderForm::label1256, _SPIDER_LABEL, "", LABEL,  0
    };
    *opts << trWidgets {
        spiderForm::label1237, _ACCEPT_COOK, "Cookies", CHECKBOX,  0
    };
    *opts << trWidgets {
        spiderForm::label1239, _PARSE_JAVA, "ParseJava", CHECKBOX,  0
    };
    *opts << trWidgets {
        spiderForm::label1242, _UPDATE_HACK, "UpdateHack", CHECKBOX,  0
    };
    *opts << trWidgets {
        spiderForm::label1243, _URL_HACK, "URLHack", CHECKBOX,  0
    };
    *opts << trWidgets {
        spiderForm::label1241, _TOL_REQ, "TolerantRequests", CHECKBOX,  0
    };
    *opts << trWidgets {
        spiderForm::label1240, _FORCE_OLD, "HTTP10", CHECKBOX,  0
    };
    *opts << trWidgets {
        spiderForm::label1238, -1, "CheckType", COMBOBOX,  0
    };
    *opts << trWidgets {
        spiderForm::label1033_2, -1, "FollowRobotsTxt", COMBOBOX,  0
    };
    *opts << trWidgets {
        spiderForm::checkSitemap, _SITEMAP, "Sitemap", CHECKBOX, 0
    };
    *opts << trWidgets {
        spiderForm::labelSitemapUrl, _SITEMAP_URL, "", LABEL, 0
    };
    *opts << trWidgets {
        spiderForm::editSitemapUrl, -1, "SitemapUrl", EDITLINE, ""
    };
    *opts << trWidgets {
        spiderForm::labelHostAlias, _HOST_ALIAS, "", LABEL, 0
    };
    *opts << trWidgets {
        spiderForm::editHostAlias, -1, "HostAlias", TEXTLINES, ""
    };
    *opts << trWidgets {
        spiderForm::labelCookiesFile, _COOKIES_FILE, "", LABEL, 0
    };
    *opts << trWidgets {
        spiderForm::editCookiesFile, -1, "CookiesFile", EDITLINE, ""
    };
}


QPlainTextEdit *optionsSpider::aliasesTooLong() const
{
    return spiderForm::editHostAlias->toPlainText().toUtf8().size() < HTS_URLMAXSIZE ? nullptr : spiderForm::editHostAlias;
}
