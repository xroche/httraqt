// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LINKDIALOG_H
#define LINKDIALOG_H

#include <QByteArray>
#include <QDialog>
#include <QStringList>
#include <QVector>

class QButtonGroup;
class QComboBox;
class QObject;
class QRadioButton;

/// Asks what to do with a link outside the mirror scope, like WinHTTrack's "Link detected" window.
class LinkDialog : public QDialog
{
        Q_OBJECT
    public:
        /// The rows, in the dialog's order. The two last ones take a host scope from the list.
        enum Rule { IgnoreLink, IgnoreDir, IgnoreDomain, PageOnly, MirrorSite, MirrorDomain, IgnoreBelow, MirrorBelow };

        /// @p question is the engine's "host/path", and @p scopes what hostScopes() gave for it.
        LinkDialog(const QString &question, const QStringList &scopes, QWidget *parent = nullptr);

        /// Gives the engine's answer for the closed dialog: "*" for Ignore all, "" for a cancel.
        QByteArray answer() const;

        /// Gives the host scopes the engine offers for @p question, narrowest first. IP addresses have none.
        static QStringList hostScopes(const char *question);

        /// Gives the engine's answer for @p rule, with @p scope the index in hostScopes(), or "" for a bad pair.
        static QByteArray ruleAnswer(int rule, int scope);

        /// Shows the dialog on @p guiObject's thread and waits for it. Call it only from the engine thread.
        static QByteArray ask(QObject *guiObject, const char *question);

    private slots:
        void scopeChanged();

    private:
        QStringList belowTexts; // the texts of the two last rows, with %s for the scope
        QVector<QRadioButton *> rows;
        QButtonGroup *group;
        QComboBox *scope;
        bool ignoreAll = false;
};

#endif
