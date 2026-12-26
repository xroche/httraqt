// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/optionspage.h"
#include "includes/OptionsDialog.h"

OptionsPage::OptionsPage(QWidget *parent, Qt::WindowFlags fl)
    : QWidget(parent, fl), parent(static_cast<OptionsDialog *>(parent)),
      opts(&this->parent->_tabTextInfos)
{
}
