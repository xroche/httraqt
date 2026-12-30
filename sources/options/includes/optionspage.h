// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2012-2017 Eduard Kalinowski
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
        /// Lines up the fields across this page's group boxes. Call once the texts are set.
        void alignGroupColumns();

    protected:
        /// Caps @p edit at @p lines lines of its own font, frame included.
        static void capLines(QPlainTextEdit *edit, int lines);

        OptionsDialog *dialog;
        QVector<trWidgets> *opts; // the dialog's list of translated and saved widgets
};

#endif
