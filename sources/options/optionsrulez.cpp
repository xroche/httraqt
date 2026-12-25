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

#include <iterator>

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

    connect(rulezForm::comboBox2008, SIGNAL(currentIndexChanged(int)), this, SLOT(onRuleType(int)));
    onRuleType(rulezForm::comboBox2008->currentIndex());

    ext[0] = rulePresetImages;
    ext[1] = rulePresetArchives;
    ext[2] = rulePresetMovies;

    chk[0] = rulezForm::label1021_3;
    chk[1] = rulezForm::label1022_2;
    chk[2] = rulezForm::label1023;

    for (int i = 0; i < PRESETS; i++) {
        connect(chk[i], SIGNAL(clicked()), this, SLOT(onInc()));
    }

    rulezForm::scanList->setToolTip(this->parent->translate(_FILTERS_TIP));
    rulezForm::comboBox2008->setToolTip(this->parent->translate(_FILTER_RULE_TIP));
    rulezForm::lineEdit356->setToolTip(this->parent->translate(_FILTER_KEYWORDS_TIP));
    rulezForm::label1094->setToolTip(this->parent->translate(_ADD_INCLUDE_TIP));
    rulezForm::label1093->setToolTip(this->parent->translate(_ADD_EXCLUDE_TIP));
    for (QCheckBox *box : {rulezForm::label1021_3, rulezForm::label1022_2, rulezForm::label1023}) {
        box->setToolTip(this->parent->translate(_SCAN_TYPE_TIP));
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
    *opts << trWidgets {
        rulezForm::labelHelp, _USE_WILDCARDS, "", LABEL,  0
    };
    *opts << trWidgets {
        rulezForm::textLabel1, _CRITERION, "", LABEL,  0
    };
    *opts << trWidgets {
        rulezForm::textLabel2, _STRING, "", LABEL,  0
    };
    *opts << trWidgets {
        rulezForm::labelExt, _TIP_GIF, "", LABEL,  0
    };
    *opts << trWidgets {
        rulezForm::scanList, -1, "WildCardFilters", TEXTEDIT,  ""
    };
    *opts << trWidgets {
        rulezForm::groupAddScan, _ADD_SCAN_RULE, "", GROUPBOX,  0
    };
    *opts << trWidgets {
        rulezForm::label1022_2, _ARCHIVES, "", CHECKBOX,  0
    };
    *opts << trWidgets {
        rulezForm::label1021_3, _IMAGES, "", CHECKBOX,  0
    };
    *opts << trWidgets {
        rulezForm::label1023, _MULTIMEDIA, "", CHECKBOX,  0
    };
}


void optionsRulez::setScanRulezToGUI()
{
    const QString st = rulezForm::scanList->toPlainText();

    // set the widgets
    for (int i = 0; i < PRESETS; i++) {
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

    for (; pos < PRESETS; pos++) {
        if (sender() == chk[pos]) {
            break;
        }
    }

    if (pos == PRESETS) {
        return;
    }

    rulezForm::scanList->setPlainText(applyRulePreset(rulezForm::scanList->toPlainText(), ext[pos], chk[pos]->isChecked()));
}

// true for include, false for exclude
void optionsRulez::onChangeLinks(bool incl)
{
    int action = rulezForm::comboBox2008->currentIndex();
    QString le = rulezForm::lineEdit356->text();
    QStringList rules;

    if (le == "" && action != 10) {
        MessageBox::exec(this, parent->translate(_ERR), parent->translate(_RULE_KEYWORDS), QMessageBox::Information);
        return;
    }

    if (!rulesForKeywords(action, incl, le, rules)) {
        MessageBox::exec(this, parent->translate(_ERR), parent->translate(_RULE_KEYWORDS) + "\n\n" + ruleExample(action),
                         QMessageBox::Information);
        return;
    }

    rulezForm::scanList->setPlainText(addRules(rulezForm::scanList->toPlainText(), rules));

    rulezForm::lineEdit356->setText("");
}


QString optionsRulez::ruleExample(int type) const
{
    static const int examples[] = { _RULE_EXAMPLE_0, _RULE_EXAMPLE_1, _RULE_EXAMPLE_2, _RULE_EXAMPLE_3,
                                    _RULE_EXAMPLE_4, _RULE_EXAMPLE_5, _RULE_EXAMPLE_6, _RULE_EXAMPLE_7,
                                    _RULE_EXAMPLE_8, _RULE_EXAMPLE_9, _RULE_EXAMPLE_10
                                  };

    if (type < 0 || type >= (int)std::size(examples)) {
        return "";
    }

    return parent->translate(_RULE_EXAMPLE) + " " + parent->translate(examples[type]);
}


void optionsRulez::onRuleType(int type)
{
    rulezForm::labelExample->setText(ruleExample(type));
    // "All links" takes no keyword.
    rulezForm::lineEdit356->setEnabled(type != 10);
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


