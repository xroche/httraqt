// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The windows that the accessibility tests walk, and the key that names a control in their allowlists.
#ifndef HTTRAQT_TESTS_A11YWINDOWS_H
#define HTTRAQT_TESTS_A11YWINDOWS_H

#include <QList>
#include <QString>
#include <QUrl>
#include <QVector>
#include <QWidget>
#include "httraqt.h"
#include "AboutDialog.h"
#include "AcceptDialog.h"
#include "BuildStringDialog.h"
#include "InsertUrlDialog.h"
#include "LinkDialog.h"
#include "LogDialog.h"
#include "OptionsDialog.h"
#include "TransferDialog.h"

// Returns the main window @p app and every dialog it opens, built but not shown. @p dir holds the log files.
inline QList<QWidget *> a11yWindows(HTTraQt *app, const QString &dir)
{
    return {
        app,
        new OptionsDialog(app),
        new AboutDialog(app),
        new AcceptDialog(app, {}, QUrl()),
        new BuildStringDialog(app, QString()),
        new InsertUrlDialog(app),
        new LinkDialog("question", {"www.example.com"}, app),
        new LogDialog(dir, false, app),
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

#endif
