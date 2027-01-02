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

#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include "includes/httraqt.h"
#include "includes/mnemonic.h"


int MessageBox::exec(QWidget *parent, const QString &title, const QString &text, QMessageBox::Icon icon,
                     QMessageBox::StandardButton defaultButton, const QString &verb, const QString &keep)
{
    QMessageBox msgBox(parent);
    msgBox.setIcon(icon);
    msgBox.setWindowTitle(title);
    msgBox.setTextFormat(Qt::PlainText); // texts carry paths and URLs
    msgBox.setText(text);

    if (icon == QMessageBox::Question) {
        msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
#ifdef Q_OS_WIN
        const bool verbs = false; // Windows keeps Yes and No, as WinHTTrack does.
#else
        const bool verbs = !verb.isEmpty();
#endif
        msgBox.button(QMessageBox::Yes)->setText(verbs ? verb : translate(_YES));
        msgBox.button(QMessageBox::No)->setText(!verbs ? translate(_NO) : keep.isEmpty() ? translate(_CANCEL) : keep);
        msgBox.setDefaultButton(defaultButton);
    } else {
        msgBox.setStandardButtons(QMessageBox::Yes);
        msgBox.button(QMessageBox::Yes)->setText(translate(_OK));
    }

    giveMnemonics({&msgBox});

    return msgBox.exec();
}


void MessageBox::execWords(QWidget *parent, const QString &title, const QString &text, const QString &words)
{
    wordsBox(parent, title, QStyle::SP_MessageBoxCritical, text.section("%1", 0, 0).trimmed(), words, text.section("%1", 1).trimmed());
}


bool MessageBox::askWords(QWidget *parent, const QString &title, const QString &above, const QString &words, const QString &below)
{
    return wordsBox(parent, title, QStyle::SP_MessageBoxQuestion, above, words, below) == QDialog::Accepted;
}


bool MessageBox::confirm(QWidget *parent, const QString &title, const QString &text, const QString &verb)
{
    QMessageBox msgBox(QMessageBox::Question, title, text, QMessageBox::NoButton, parent);
    QPushButton *act = msgBox.addButton(verb, QMessageBox::AcceptRole);
    QPushButton *cancel = msgBox.addButton(QMessageBox::Cancel);
    cancel->setText(translate(_CANCEL));
    msgBox.setDefaultButton(cancel);
    giveMnemonics({&msgBox});
    msgBox.exec();
    return msgBox.clickedButton() == act;
}


bool MessageBox::confirmWords(QWidget *parent, const QString &title, const QString &above, const QString &words, const QString &verb)
{
    return wordsBox(parent, title, QStyle::SP_MessageBoxQuestion, above, words, QString(), verb) == QDialog::Accepted;
}


int MessageBox::wordsBox(QWidget *parent, const QString &title, QStyle::StandardPixmap iconId, const QString &aboveText,
                         const QString &words, const QString &belowText, const QString &verb)
{
    QDialog box(parent);
    box.setWindowTitle(title);
    QGridLayout *grid = new QGridLayout(&box);

    QLabel *icon = new QLabel;
    const int iconSize = box.style()->pixelMetric(QStyle::PM_MessageBoxIconSize, nullptr, &box);
    icon->setPixmap(box.style()->standardIcon(iconId, nullptr, &box).pixmap(iconSize));
    grid->addWidget(icon, 0, 0, 3, 1, Qt::AlignTop);

    QLabel *above = new QLabel(aboveText);
    QLabel *below = new QLabel(belowText);
    above->setObjectName("wordsAbove");
    below->setObjectName("wordsBelow");

    for (QLabel *l : {above, below}) {
        l->setTextFormat(Qt::PlainText);
        l->setWordWrap(true);
    }

    // the list scrolls, so the text and the buttons stay on screen
    QPlainTextEdit *list = new QPlainTextEdit(words);
    list->setObjectName("wordList");
    list->setReadOnly(true);
    list->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard); // a caret shows the focus
    // The description leaves out the list, because it can be too long to read aloud.
    QStringList message;

    for (const QString &t : {aboveText.trimmed(), belowText.trimmed()}) {
        if (!t.isEmpty()) {
            message << t;
        }
    }

    box.setAccessibleDescription(message.join('\n'));
    list->setAccessibleName(message.value(0));

    QDialogButtonBox *buttons;

    if (!verb.isEmpty()) {
        buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
        buttons->addButton(verb, QDialogButtonBox::AcceptRole);
        buttons->button(QDialogButtonBox::Cancel)->setText(translate(_CANCEL));
    } else if (iconId == QStyle::SP_MessageBoxQuestion) {
        buttons = new QDialogButtonBox(QDialogButtonBox::Yes | QDialogButtonBox::No);
        buttons->button(QDialogButtonBox::Yes)->setText(translate(_YES));
        buttons->button(QDialogButtonBox::No)->setText(translate(_NO));
    } else {
        buttons = new QDialogButtonBox(QDialogButtonBox::Ok);
        buttons->button(QDialogButtonBox::Ok)->setText(translate(_OK));
    }

    giveMnemonics({buttons});

    QObject::connect(buttons, &QDialogButtonBox::accepted, &box, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &box, &QDialog::reject);

    grid->addWidget(above, 0, 1);
    grid->addWidget(list, 1, 1);
    grid->addWidget(below, 2, 1);
    grid->addWidget(buttons, 3, 0, 1, 2);
    // The question warns before a start, so a reflex Enter answers No.
    QPushButton *def = buttons->button(!verb.isEmpty() ? QDialogButtonBox::Cancel
                                       : iconId == QStyle::SP_MessageBoxQuestion ? QDialogButtonBox::No : QDialogButtonBox::Ok);
    def->setDefault(true);
    def->setFocus();
    return box.exec();
}
