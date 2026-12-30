// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "focusring.h"

#include <QApplication>
#include <QFocusEvent>
#include <QFocusFrame>
#include <QPointer>
#include <QStyle>

namespace
{
// Moves one focus frame to each control that keyboard focus reaches, and hides it on mouse focus.
class FocusRing : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::FocusIn && watched->isWidgetType()) {
            const Qt::FocusReason reason = static_cast<QFocusEvent *>(event)->reason();
            QWidget *w = static_cast<QWidget *>(watched);
            const bool keyboard = reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason
                                  || reason == Qt::ShortcutFocusReason;

            if (keyboard && !w->isWindow()) {
                if (frame.isNull()) {
                    frame = new QFocusFrame(w); // the frame moves to the parent of each control it rings
                }

                frame->setWidget(w);
            } else if (!frame.isNull() && frame->widget() != w) {
                frame->setWidget(nullptr);
            }
        }

        return false;
    }

private:
    QPointer<QFocusFrame> frame;
};
}

void installFocusRing()
{
    static bool done = false;

    if (done || qApp->style()->name().compare("fusion", Qt::CaseInsensitive) != 0) {
        return;
    }

    done = true;
    qApp->installEventFilter(new FocusRing(qApp));
}
