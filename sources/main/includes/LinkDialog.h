// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef LINKDIALOG_H
#define LINKDIALOG_H

#include <QByteArray>
#include <QDialog>
#include <QStringList>

class QButtonGroup;
class QComboBox;

/// Asks what to do with a link outside the mirror scope, like WinHTTrack's "Link detected" window.
class LinkDialog : public QDialog
{
        Q_OBJECT
    public:
        /// The rows, in creation order. The last two use the host chosen in the scope menu.
        enum Rule { IgnoreLink, IgnoreDir, IgnoreDomain, PageOnly, MirrorSite, MirrorDomain, IgnoreBelow, MirrorBelow };

        /// @p question is the engine's "host/path", and @p scopes is hostScopes() of it.
        LinkDialog(const QString &question, const QStringList &scopes, QWidget *parent = nullptr);

        /// Returns the engine's answer once the dialog is closed: "*" for Ignore all, "" (ignore the link) if rejected.
        QByteArray answer() const;

        /// Returns the host scopes the engine offers for @p question, narrowest first. IP addresses have none.
        static QStringList hostScopes(const char *question);

        /// Returns the engine's answer for @p rule, or "" for no such rule.
        /// @p scope is an index in hostScopes(), or -1 for none, which only the last two rules need.
        static QByteArray ruleAnswer(int rule, int scope);

    private:
        QButtonGroup *group;
        QComboBox *scopeMenu;
        bool ignoreAll = false;
};

#endif
