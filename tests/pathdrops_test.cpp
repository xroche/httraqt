// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Do the base path and URL list fields refuse a dragged network path, and still take a local one?

#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <QApplication>
#include <QDropEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QStandardPaths>
#include <QUrl>
#include "httraqt.h"

namespace
{
[[noreturn]] void fail(const QString &why)
{
    std::printf("FAIL: %s\n", qPrintable(why));
    std::fflush(nullptr);
    std::_Exit(1);
}

/// Drags @p mime onto @p field and drops it. Returns the field's text after the drop.
QString drop(QLineEdit *field, const QMimeData &mime)
{
    field->clear();
    // Newer Qt deprecates the QPoint constructor for one taking QPointF.
    using Pos = std::conditional_t<std::is_constructible_v<QDragEnterEvent, QPointF, Qt::DropActions,
          const QMimeData *, Qt::MouseButtons, Qt::KeyboardModifiers>, QPointF, QPoint>;
    QDragEnterEvent enter(Pos(5, 5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(field, &enter);
    QDropEvent dropped(QPointF(5, 5), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(field, &dropped);
    return field->text();
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);

    for (const char *name : {"editBasePath", "label1286"}) {
        QLineEdit *field = app->findChild<QLineEdit *>(name);

        if (field == nullptr) {
            fail(QString("no field ") + name);
        }

        QMimeData local;
        local.setText("/tmp/site");

        if (drop(field, local) != "/tmp/site") {
            fail(QString(name) + " does not take a local path, so the test sees no drop: " + field->text());
        }

        QMimeData share, url;
        share.setText("\\\\host\\share");
        url.setUrls({QUrl("file://host/share/x")});

        for (const QMimeData *m : {&share, &url}) {
            if (!drop(field, *m).isEmpty()) {
                fail(QString(name) + " takes a network drop: " + field->text());
            }
        }
    }

    std::printf("pathdrops: all checks passed\n");
    std::fflush(nullptr);
    std::_Exit(0); // the main window is not torn down
}
