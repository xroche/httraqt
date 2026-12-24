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
#include "includes/optionsmime.h"
#include "../main/includes/httraqt.h"

optionsMime::optionsMime(QWidget* parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), Ui::mimeForm()
{
    setupUi(this);

    this->parent = static_cast<OptionsDialog*>(parent);

    ident << mimeForm::ident01 << mimeForm::ident02 << mimeForm::ident03 << mimeForm::ident04 << mimeForm::ident05 << mimeForm::ident06 << mimeForm::ident07 << mimeForm::ident08;
    mime << mimeForm::mime01 << mimeForm::mime02 << mimeForm::mime03 << mimeForm::mime04 << mimeForm::mime05 << mimeForm::mime06 << mimeForm::mime07 << mimeForm::mime08;

    // WinHTTrack presets, after an empty entry so a saved empty row loads without adding one.
    const QStringList extensions = {"", "php", "cgi", "asp", "php3", "php4", "php2", "jsp", "pl", "cfm", "php,php3,asp", "asp,exe", "pl,cgi", "php3,php,php4,php2,cgi,asp,jsp,pl,cfm"};
    const QStringList mimeTypes = {"", "text/html", "text/text", "image/gif", "image/jpeg", "image/png", "application/x-zip", "application/x-tar.gz", "application/x-rar", "application/x-mp3", "application/x-mov", "application/octet-stream"};

    for (int i = 0; i < ident.size(); i++) {
        ident[i]->setEditable(true);
        ident[i]->insertItems(0, extensions);
        mime[i]->setEditable(true);
        mime[i]->insertItems(0, mimeTypes);
        // WinHTTrack does not complete, and completion would turn a typed "js" into "jsp".
        ident[i]->setCompleter(nullptr);
        mime[i]->setCompleter(nullptr);
        ident[i]->setToolTip(this->parent->translate(_FILE_TYPE_TIP));
        mime[i]->setToolTip(this->parent->translate(_MIME_TYPE_TIP));
    }

    opts = &(static_cast<OptionsDialog*>(this->parent))->_tabTextInfos;

    initTextPoints();
}

optionsMime::~optionsMime()
{
}


void optionsMime::initTextPoints()
{
    *opts << trWidgets {
        mimeForm::groupBox_3, _MIME_ASSOC, "", GROUPBOX,  0
    };
    *opts << trWidgets {
        mimeForm::label1294, _FILE_TYPES, "", LABEL,  0
    };
    *opts << trWidgets {
        mimeForm::label1295, _MIME_ID, "", LABEL,  0
    };

    for (int i = 0; i < 8; i++) {
        *opts << trWidgets {
            ident[i], -1, QString().asprintf("MIMEDefsExt%d", (i + 1)), COMBOBOX, ""
        };
        *opts << trWidgets {
            mime[i], -1, QString().asprintf("MIMEDefsMime%d", (i + 1)), COMBOBOX, ""
        };
    }
}

void optionsMime::onMIME()
{
    for (int i = 0; i < 8; i++) {
        if (mime[i]->currentText().length() > 0 && ident[i]->currentText().length() > 0) {
            ident[i]->setEnabled(true);
            mime[i]->setEnabled(true);

            if (i < 7) {
                ident[i + 1]->setEnabled(true);
                mime[i + 1]->setEnabled(true);
            }

            continue;
        }

        if (mime[i]->currentText().length() == 0 && ident[i]->currentText().length() == 0) {
            ident[i]->setEnabled(false);
            mime[i]->setEnabled(false);
        }
    }
}


/*$SPECIALIZATION$*/


