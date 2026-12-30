// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2012-2017 Eduard Kalinowski
// Copyright (C) 2026 Xavier Roche

#include "includes/optionspage.h"
#include "includes/OptionsDialog.h"

#include <QGridLayout>
#include <QGroupBox>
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


void OptionsPage::alignGroupColumns()
{
    QList<QGridLayout *> grids;

    for (QGroupBox *group : findChildren<QGroupBox *>()) {
        if (QGridLayout *grid = qobject_cast<QGridLayout *>(group->layout())) {
            grids << grid;
        }
    }

    int width[2] = {0, 0};

    for (QGridLayout *grid : std::as_const(grids)) {
        for (int i = 0; i < grid->count(); i++) {
            int row, column, rows, columns;
            grid->getItemPosition(i, &row, &column, &rows, &columns);

            if (column < 2 && columns == 1) {
                width[column] = qMax(width[column], grid->itemAt(i)->sizeHint().width());
            }
        }
    }

    for (QGridLayout *grid : std::as_const(grids)) {
        grid->setColumnMinimumWidth(0, width[0]);
        grid->setColumnMinimumWidth(1, width[1]);
    }
}
