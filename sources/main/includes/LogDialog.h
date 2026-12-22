// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LOGDIALOG_H
#define LOGDIALOG_H

#include <QByteArray>
#include <QDialog>
#include <QFile>

class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

/// Returns the lines of @p text without the "Debug:" lines when @p hide has bit 1,
/// and without the "Info:" lines when it has bit 2, as WinHTTrack's log filter does.
QString filterLog(const QString &text, int hide);

/// Shows a project's hts-log.txt or hts-err.txt, and the lines the engine adds to it,
/// like WinHTTrack's log window.
class LogDialog : public QDialog
{
        Q_OBJECT
    public:
        /// Opens the log in folder @p dir, or its error log when @p errors is true.
        LogDialog(const QString &dir, bool errors, QWidget *parent = nullptr);

    public slots:
        /// Shows the lines added to the file since the last call.
        void readMore();

    private slots:
        void reload();
        void switchLog();
        void findNext();

    private:
        QString dir;
        bool errors;
        QFile file;
        QByteArray partial; // the bytes after the last end of line
        QComboBox *filter;
        QLineEdit *findText;
        QPushButton *switchButton;
        QPlainTextEdit *text;
};

#endif
