// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ACCEPTDIALOG_H
#define ACCEPTDIALOG_H

#include <QDialog>
#include <QMap>
#include <QVector>

class QComboBox;

/// Edits the Accept header of each kind of link, as WinHTTrack's dialog does.
/// VALUES maps acceptProfileKey() to the row's text, empty for Automatic. The
/// dialog changes VALUES only on OK, and VALUES must outlive the dialog.
class AcceptDialog : public QDialog
{
        Q_OBJECT

    public:
        AcceptDialog(QWidget *parent, QMap<QString, QString> &values);

    private slots:
        void onOk();
        void showPresets();

    private:
        QMap<QString, QString> &values;
        QVector<QComboBox *> rows;
        QVector<const char *> kinds; // null for the Default row
};

#endif
