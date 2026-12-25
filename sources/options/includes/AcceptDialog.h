// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef ACCEPTDIALOG_H
#define ACCEPTDIALOG_H

#include <QDialog>
#include <QMap>
#include <QUrl>
#include <QVector>

class QComboBox;

/// Edits the Accept header of each kind of link, as WinHTTrack's dialog does.
/// VALUES maps acceptProfileKey() to the row's text, empty for Automatic.
/// Read values() once exec() returns Accepted. HELP is the guide page the Help button opens.
class AcceptDialog : public QDialog
{
        Q_OBJECT

    public:
        AcceptDialog(QWidget *parent, const QMap<QString, QString> &values, const QUrl &help);
        QMap<QString, QString> values() const;

    private slots:
        void showPresets();

    private:
        QVector<QComboBox *> rows;
        QVector<const char *> kinds; // acceptRows()
};

#endif
