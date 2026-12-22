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

#include "includes/optionsrulez.h"
#include "includes/OptionsDialog.h"
#include "../main/includes/httraqt.h"
#include "../main/includes/scanrules.h"


optionsRulez::optionsRulez(QWidget* parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), Ui::rulezForm()
{
    setupUi(this);

    this->parent = static_cast<OptionsDialog*>(parent);

    QString t = this->parent->translate(LISTDEF_1);
    QStringList sl = t.split("\n");
    rulezForm::comboBox2008->addItems(sl);

    ext[0] = "+*.odt +*.tex +*.pdf +*.doc +*.docx +*.rtf +*.txt +*.ps";
    ext[1] = "+*.gif +*.jpg +*.png +*.jpeg +*.ico +*.tif +*.bmp";
    ext[2] = "+*.zip +*.tar +*.tgz +*.gz +*.rar +*.z +*.exe +*.7z";
    ext[3] = "+*.mov +*.mpg +*.mpeg +*.avi +*.asf +*.mp3 +*.mp2 +*.rm +*.wav +*.vob +*.mkv +*.qt +*.swf +*.vid +*.ac3 +*.wma +*.wmv";

    chk[0] = rulezForm::label1023_2;
    chk[1] = rulezForm::label1021_3;
    chk[2] = rulezForm::label1022_2;
    chk[3] = rulezForm::label1023;

    for (int i = 0; i < 4; i++) {
        connect(chk[i], SIGNAL(clicked()), this, SLOT(onInc()));
    }

    opts = &(static_cast<OptionsDialog*>(this->parent))->_tabTextInfos;

    initTextPoints();

    connect(rulezForm::label1094, SIGNAL(clicked()), this, SLOT(onIncludedLinks()));
    connect(rulezForm::label1093, SIGNAL(clicked()), this, SLOT(onExcludedLinks()));

    connect(rulezForm::scanList, SIGNAL(textChanged()), this, SLOT(setScanRulezToGUI()));
}


optionsRulez::~optionsRulez()
{
}


void optionsRulez::initTextPoints()
{
    *opts << (trWidgets) {
        rulezForm::labelHelp, _USE_WILDCARDS, "", LABEL,  0
    };
    *opts << (trWidgets) {
        rulezForm::textLabel1, _CRITERION, "", LABEL,  0
    };
    *opts << (trWidgets) {
        rulezForm::textLabel2, _STRING, "", LABEL,  0
    };
    *opts << (trWidgets) {
        rulezForm::labelExt, _TIP_GIF, "", LABEL,  0
    };
    *opts << (trWidgets) {
        rulezForm::scanList, -1, "WildCardFilters", TEXTEDIT,  ""
    };
    *opts << (trWidgets) {
        rulezForm::groupAddScan, _ADD_SCAN_RULE, "", GROUPBOX,  0
    };
    *opts << (trWidgets) {
        rulezForm::label1023_2, _DOCUMENTS, "", CHECKBOX,  0
    };
    *opts << (trWidgets) {
        rulezForm::label1022_2, _ARCHIVES, "", CHECKBOX,  0
    };
    *opts << (trWidgets) {
        rulezForm::label1021_3, _IMAGES, "", CHECKBOX,  0
    };
    *opts << (trWidgets) {
        rulezForm::label1023, _MULTIMEDIA, "", CHECKBOX,  0
    };
}


void optionsRulez::setScanRulezToGUI()
{
    const QString st = rulezForm::scanList->toPlainText();

    // set the widgets
    for (int i = 0; i < 4; i++) {
        detectTypeInc(st, i);
    }
}


void optionsRulez::detectTypeInc(const QString &st, int i)
{
    chk[i]->setChecked(rulesHoldPreset(st, ext[i]));
}


void optionsRulez::onInc()
{
    int pos = 0;

    for (; pos < 4; pos++) {
        if (sender() == chk[pos]) {
            break;
        }
    }

    if (pos == 4) {
        return;
    }

    rulezForm::scanList->setText(applyRulePreset(rulezForm::scanList->toPlainText(), ext[pos], chk[pos]->isChecked()));
}

// true for include, false for exclude
void optionsRulez::onChangeLinks(bool incl)
{
    int action = rulezForm::comboBox2008->currentIndex();
    QString le = rulezForm::lineEdit356->text();
    QStringList rules;

    if (le == "" && action != 10) {
        return;
    }

    le.remove("*.");

    if (!rulesForKeywords(action, incl, le, rules)) {
        MessageBox::exec(this, parent->translate(_ERR), parent->translate(_RULE_KEYWORDS), QMessageBox::Information);
        return;
    }

    // the same rules with either sign give way to the new ones
    QStringList drop;

    for (const QString &r : rules) {
        drop << "+" + r.mid(1) << "-" + r.mid(1);
    }

    const QString kept = applyRulePreset(rulezForm::scanList->toPlainText(), drop.join(' '), false);
    QString box = rules.join(' ');

    if (!kept.isEmpty()) {
        box += " " + kept;
    }

    rulezForm::scanList->setText(box);

    rulezForm::lineEdit356->setText("");
}


void optionsRulez::onExcludedLinks()
{
    onChangeLinks(false);
}


void optionsRulez::onIncludedLinks()
{
    onChangeLinks(true);
}


/*$SPECIALIZATION$*/


