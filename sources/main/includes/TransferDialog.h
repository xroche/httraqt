// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef TRANSFERDIALOG_H
#define TRANSFERDIALOG_H

#include <functional>
#include <QDialog>
#include <QStringList>
#include <QVector>

#include "httraqt.h"

class QCheckBox;
class QComboBox;
class QPlainTextEdit;
class QProgressBar;

/// Shows the details of one running transfer, like WinHTTrack's "File download information" window.
class TransferDialog : public QDialog
{
        Q_OBJECT
    public:
        /// @p rows gives a copy of the active progress rows, and @p key is the transferKey() of the row shown first.
        TransferDialog(std::function<QVector<t_StatsBuffer>()> rows, const QString &key, QWidget *parent = nullptr);

    public slots:
        /// Reads the rows again, unless the window is frozen.
        void refresh();

    private slots:
        void pick(int index);

    private:
        std::function<QVector<t_StatsBuffer>()> rows;
        QString key;
        QStringList keys; // the transferKey() of each list item
        QComboBox *list;
        QProgressBar *bar;
        QPlainTextEdit *text;
        QCheckBox *freeze;
};

#endif
