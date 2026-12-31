// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <utility>

#include "includes/TransferDialog.h"
#include "includes/mnemonic.h"
#include "includes/transferrow.h"
#include "includes/translator.h"

TransferDialog::TransferDialog(std::function<QVector<t_StatsBuffer>()> source, const QString &rowKey, QWidget *parent)
    : QDialog(parent), rows(std::move(source)), key(rowKey)
{
    setWindowTitle(cTranslator::translate(_TRANSFER_INFO));
    list = new QComboBox(this);
    list->setToolTip(cTranslator::translate(_TRANSFER_LIST_TIP));
    list->setAccessibleName(cTranslator::translate(_TRANSFER_LIST_TIP));
    bar = new QProgressBar(this);
    bar->setRange(0, 100);
    text = new QPlainTextEdit(this);
    text->setReadOnly(true);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard); // a caret shows the focus
    text->setMinimumSize(420, 300);
    freeze = new QCheckBox(cTranslator::translate(_FREEZE_WINDOW), this);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->button(QDialogButtonBox::Close)->setText(cTranslator::translate(_CLOSE));

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(list);
    layout->addWidget(bar);
    QLabel *more = new QLabel(cTranslator::translate(_MORE_INFO), this);
    more->setBuddy(text);
    layout->addWidget(more);
    layout->addWidget(text);
    layout->addWidget(freeze);
    layout->addWidget(buttons);
    giveMnemonics({this});

    connect(list, &QComboBox::currentIndexChanged, this, &TransferDialog::pick);
    connect(buttons, &QDialogButtonBox::rejected, this, &TransferDialog::reject);
    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &TransferDialog::refresh);
    timer->start(250);
    refresh();
}

void TransferDialog::refresh()
{
    if (freeze->isChecked()) {
        return;
    }

    const QVector<t_StatsBuffer> now = rows();
    QStringList nowKeys;

    for (const t_StatsBuffer &row : now) {
        nowKeys << transferKey(row);
    }

    const QSignalBlocker block(list);

    if (nowKeys != keys) {
        keys = nowKeys;
        list->clear();

        for (const t_StatsBuffer &row : now) {
            list->addItem(row.file);
        }
    }

    const int at = keys.indexOf(key);
    list->setCurrentIndex(at);

    if (at < 0) {
        text->setPlainText(cTranslator::translate(_TRANSFER_OVER));
        bar->setRange(0, 100);
        bar->setValue(0);
        return;
    }

    const t_StatsBuffer &row = now[at];
    bar->setRange(0, row.sizeTotal < 0 ? 0 : 100); // 0..0 is a busy bar
    bar->setValue(row.sizeTotal > 0 ? int(100 * row.size / row.sizeTotal) : 0);

    if (text->toPlainText() != row.details) {
        text->setPlainText(row.details);
    }
}

void TransferDialog::pick(int index)
{
    key = keys.value(index);
    refresh();
}
