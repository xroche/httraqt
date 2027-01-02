// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#ifndef CRASHDIALOG_H
#define CRASHDIALOG_H

#include <functional>
#include <QDialog>
#include <QString>
#include <QUrl>

/// Returns the path of the newest report in @p dir that no earlier call returned, or "" if there is none.
/// It records that report as seen in @p dir, so the next start does not show it again.
QString takeNewCrashReport(const QString &dir);

/// Returns a short summary of @p report for a public bug report: the signal, the thread and the first frames.
/// It drops folders and absolute addresses, so it holds no user name.
QString crashSummary(const QString &report);

/// Shows a crash report saved by an earlier run, with buttons to copy it, open its folder and report a bug.
class CrashDialog : public QDialog
{
        Q_OBJECT
    public:
        /// @p open opens a URL in the browser or the file manager.
        CrashDialog(const QString &reportPath, const std::function<void(const QUrl &)> &open, QWidget *parent = nullptr);
};

#endif
