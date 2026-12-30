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
// Moves one focus frame to the focused control while the user moves focus by keyboard, and hides it after a click.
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

            if (reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason || reason == Qt::ShortcutFocusReason) {
                keyboard = true;
            } else if (reason == Qt::MouseFocusReason) {
                keyboard = false;
            } // other reasons, such as a closed popup or dialog, keep the mode

            if (keyboard && !w->isWindow()) {
                if (frame.isNull()) {
                    frame = new QFocusFrame(w); // the frame moves to the parent of each control it rings
                }

                frame->setWidget(w);
            } else if (!frame.isNull()) {
                frame->setWidget(nullptr);
            }
        } else if (event->type() == QEvent::FocusOut && !frame.isNull() && watched == frame->widget()
                   && QApplication::focusWidget() == nullptr) {
            frame->setWidget(nullptr);
        }

        return false;
    }

private:
    QPointer<QFocusFrame> frame;
    bool keyboard = false;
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
