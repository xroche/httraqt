// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Lists the windows the accessibility tests walk, and names the controls in their allowlists.
#ifndef HTTRAQT_TESTS_A11YWINDOWS_H
#define HTTRAQT_TESTS_A11YWINDOWS_H

#include <QList>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QString>
#include <QUrl>
#include <QVector>
#include <QWidget>
#include "check.h"
#include "httraqt.h"
#include "AboutDialog.h"
#include "AcceptDialog.h"
#include "BuildStringDialog.h"
#include "crashdialog.h"
#include "InsertUrlDialog.h"
#include "LinkDialog.h"
#include "LogDialog.h"
#include "OptionsDialog.h"
#include "TransferDialog.h"

// Returns the main window @p app and every dialog it opens, built but not shown. @p dir holds the log files.
// The browser login window is left out, because it needs Qt WebEngine, which some builds lack.
inline QList<QWidget *> a11yWindows(HTTraQt *app, const QString &dir)
{
    return {
        app,
        new OptionsDialog(app),
        new AboutDialog(app),
        new AcceptDialog(app, {}, QUrl()),
        new BuildStringDialog(app, QString()),
        new CrashDialog(dir + "/crash-20270101-000000-1.txt", [](const QUrl &) {}, app),
        new InsertUrlDialog(app),
        new LinkDialog("question", {"www.example.com"}, app),
        new LogDialog(dir, false /* errors */, app),
        new TransferDialog([]() { return QVector<t_StatsBuffer>(); }, QString(), app),
    };
}

// Returns the page or dialog around @p w, the nearest HTTraQt class.
inline QWidget *a11yOwner(const QWidget *w)
{
    for (QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) {
        if (p->metaObject()->className()[0] != 'Q') {
            return p;
        }
    }

    return w->window();
}

// Returns Owner::objectName, or Owner::Class#N for the Nth unnamed control of that class in its owner.
inline QString a11yKey(const QWidget *w)
{
    const QWidget *owner = a11yOwner(w);
    const QString key = QString(owner->metaObject()->className()) + "::" + w->objectName();

    if (!w->objectName().isEmpty()) {
        return key;
    }

    int n = 0;

    for (const QWidget *c : owner->findChildren<QWidget *>()) {
        if (c->objectName().isEmpty() && a11yOwner(c) == owner && c->metaObject() == w->metaObject()) {
            n++;

            if (c == w) {
                break;
            }
        }
    }

    return key + w->metaObject()->className() + "#" + QString::number(n);
}

// Returns the keys of @p lines, each line up to its first ": ", sorted.
inline QStringList a11yKeysOf(const QStringList &lines)
{
    QStringList keys;

    for (const QString &line : lines) {
        keys << line.section(": ", 0, 0);
    }

    keys.sort();
    return keys;
}

// Returns each line of @p found that no entry of @p gaps covers, then each entry that covers no line.
// An entry covers a line that starts with it, followed by ":" or " (".
inline QStringList a11yGapFailures(const QStringList &found, const QMap<QString, QString> &gaps)
{
    QStringList left;
    QSet<QString> used;

    for (const QString &line : found) {
        bool covered = false;

        for (auto it = gaps.cbegin(); it != gaps.cend(); ++it) {
            if (line.startsWith(it.key() + ":") || line.startsWith(it.key() + " (")) {
                used << it.key();
                covered = true;
            }
        }

        if (!covered) {
            left << line;
        }
    }

    for (auto it = gaps.cbegin(); it != gaps.cend(); ++it) {
        if (!used.contains(it.key())) {
            left << it.key() + ": is in the allowlist, but passes now";
        }
    }

    return left;
}

// Fails once for each line a11yGapFailures() returns.
inline void a11yExpectGaps(const QStringList &found, const QMap<QString, QString> &gaps)
{
    for (const QString &line : a11yGapFailures(found, gaps)) {
        expect(false, qPrintable(line));
    }
}

#endif
