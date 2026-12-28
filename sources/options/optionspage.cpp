// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/optionspage.h"
#include "includes/OptionsDialog.h"

#include <QPlainTextEdit>

OptionsPage::OptionsPage(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), dialog(static_cast<OptionsDialog *>(parent)),
      opts(&this->dialog->_tabTextInfos)
{
}


void OptionsPage::capLines(QPlainTextEdit *edit, int lines)
{
    edit->setMaximumHeight(lines * edit->fontMetrics().lineSpacing() + 2 * (edit->frameWidth() + qRound(edit->document()->documentMargin())));
}
