// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <httrack-library.h>

#include "../main/includes/translator.h"
#include "includes/AcceptDialog.h"
#include "../main/includes/mnemonic.h"
#include "../main/includes/fitscreen.h"
#include "../main/includes/acceptrows.h"

static int kindLabel(const char *kind)
{
    static const struct {
        const char *kind;
        int label;
    } labels[] = {{"document", _ACCEPT_DOCUMENT}, {"iframe", _ACCEPT_IFRAME}, {"frame", _ACCEPT_FRAME},
        {"image", _ACCEPT_IMAGE}, {"style", _ACCEPT_STYLE}, {"script", _ACCEPT_SCRIPT}, {"font", _ACCEPT_FONT},
        {"audio", _ACCEPT_AUDIO}, {"video", _ACCEPT_VIDEO}, {"object", _ACCEPT_OBJECT}, {"embed", _ACCEPT_EMBED}};

    for (const auto &l : labels) {
        if (qstrcmp(l.kind, kind) == 0) {
            return l.label;
        }
    }

    return -1;
}

static QString browserLabel(const QString &browser)
{
    return browser == "chrome" ? QString("Chrome") : browser == "firefox" ? QString("Firefox") : cTranslator::translate(_ACCEPT_LEGACY);
}

AcceptDialog::AcceptDialog(QWidget *parent, const QMap<QString, QString> &values, const QUrl &help)
    : QDialog(parent), kinds(acceptRows())
{
    setWindowTitle(cTranslator::translate(_ACCEPT_HEADERS));

    QVBoxLayout *top = new QVBoxLayout(this);
    QLabel *tip = new QLabel(cTranslator::translate(_ACCEPT_HEADERS_TIP));
    tip->setWordWrap(true);
    top->addWidget(tip);

    QFormLayout *form = new QFormLayout;
    top->addLayout(form);

    for (const char *kind : kinds) {
        QComboBox *row = new QComboBox;
        row->setEditable(true);
        row->setInsertPolicy(QComboBox::NoInsert);
        row->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        row->setMinimumContentsLength(48);
        row->lineEdit()->setMaxLength(HTS_ACCEPT_MAXSIZE - 1);
        row->addItem(cTranslator::translate(_ACCEPT_AUTO));
        row->addItems(acceptChoices(kind));

        const QString v = values.value(acceptProfileKey(kind));

        if (v.isEmpty()) {
            row->setCurrentIndex(0);
        } else {
            row->setCurrentText(v);
        }

        connect(row, &QComboBox::editTextChanged, this, &AcceptDialog::showPresets);
        const int label = kind != nullptr ? kindLabel(kind) : _ACCEPT_DEFAULT;
        form->addRow(label >= 0 ? cTranslator::translate(label) : QString::fromLatin1(kind), row);
        rows << row;
    }

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setObjectName("buttonOk");
    buttons->button(QDialogButtonBox::Ok)->setText(cTranslator::translate(_OK));
    buttons->button(QDialogButtonBox::Cancel)->setObjectName("buttonCancel");
    buttons->button(QDialogButtonBox::Cancel)->setText(cTranslator::translate(_CANCEL));
    // Help goes last on every platform, as in the wizard.
    QPushButton *helpButton = new QPushButton(cTranslator::translate(_HELP));
    helpButton->setObjectName("buttonHelp");
    helpButton->setAutoDefault(false);
    connect(helpButton, &QPushButton::clicked, this, [help]() {
        QDesktopServices::openUrl(help);
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    QHBoxLayout *buttonRow = new QHBoxLayout;
    buttonRow->addWidget(buttons, 1);
    buttonRow->addWidget(helpButton);
    top->addLayout(buttonRow);
    giveMnemonics({this});

    showPresets();
    fitWindow(this);
}

// Each row's tooltip names the browsers that send its text.
void AcceptDialog::showPresets()
{
    for (int i = 0; i < rows.size(); i++) {
        QStringList names;

        for (const QString &b : acceptPresetBrowsers(kinds[i], rows[i]->currentText())) {
            names << browserLabel(b);
        }

        const bool automatic = rows[i]->currentText() == cTranslator::translate(_ACCEPT_AUTO);
        rows[i]->setToolTip(automatic ? cTranslator::translate(_ACCEPT_HEADERS_TIP) : names.join(", "));
    }
}

QMap<QString, QString> AcceptDialog::values() const
{
    QMap<QString, QString> v;

    for (int i = 0; i < rows.size(); i++) {
        const QString t = rows[i]->currentText();
        v[acceptProfileKey(kinds[i])] = t == cTranslator::translate(_ACCEPT_AUTO) ? QString() : t;
    }

    return v;
}
