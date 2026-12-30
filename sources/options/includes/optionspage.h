// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef OPTIONSPAGE_H
#define OPTIONSPAGE_H

#include <QVector>
#include <QWidget>

class QPlainTextEdit;

class OptionsDialog;
struct trWidgets;

// Base of the options dialog pages. It creates no widget of its own.
class OptionsPage : public QWidget
{
    public:
        /// @p parent must be the OptionsDialog that owns the page.
        OptionsPage(QWidget *parent, Qt::WindowFlags fl);
        /// Gives the label and field columns of the grids in this page's group boxes one width each, so fields line up across groups. Call once the texts are set.
        void alignGroupColumns();

    protected:
        /// Caps @p edit at @p lines lines of its own font, frame included.
        static void capLines(QPlainTextEdit *edit, int lines);

        OptionsDialog *dialog;
        QVector<trWidgets> *opts; // the dialog's list of translated and saved widgets
};

#endif
