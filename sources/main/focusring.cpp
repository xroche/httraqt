// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "focusring.h"

#include <algorithm>

#include <QAbstractButton>
#include <QApplication>
#include <QDialogButtonBox>
#include <QFocusEvent>
#include <QFocusFrame>
#include <QLayout>
#include <QPointer>
#include <QProxyStyle>
#include <QStyle>

namespace
{
// Puts the frame above the control, in the window, so a parent without margins does not clip it.
class AboveStyle : public QProxyStyle
{
public:
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *returnData) const override
    {
        return hint == SH_FocusFrame_AboveWidget ? 1 : QProxyStyle::styleHint(hint, option, widget, returnData);
    }
};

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
                    frame = new QFocusFrame(w);
                    QStyle *above = new AboveStyle;
                    above->setParent(frame); // deleted with the frame
                    frame->setStyle(above);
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

namespace
{
void orderTabs(const QList<QWidget *> &before, QDialogButtonBox *box, const QList<QWidget *> &after)
{
    QList<QAbstractButton *> buttons = box->buttons();
    std::sort(buttons.begin(), buttons.end(), [box](QAbstractButton * a, QAbstractButton * b) {
        return box->layout()->indexOf(a) < box->layout()->indexOf(b);
    });
    // Tab reaching the box would jump to its proxy, the first button.
    box->setFocusProxy(nullptr);
    QList<QWidget *> order = before;
    order.append(QList<QWidget *>(buttons.cbegin(), buttons.cend()));
    order.append(after);

    for (qsizetype i = 1; i < order.size(); i++) {
        QWidget::setTabOrder(order[i - 1], order[i]);
    }
}

// Orders Tab again after a style change, which gives the box its proxy back.
class TabReorder : public QObject
{
    public:
        TabReorder(const QList<QWidget *> &first, QDialogButtonBox *buttonBox, const QList<QWidget *> &last)
            : QObject(buttonBox), box(buttonBox), before(first), after(last) {}

        bool eventFilter(QObject *, QEvent *event) override
        {
            if (event->type() == QEvent::StyleChange) {
                // The box sets its proxy after the filters run.
                QMetaObject::invokeMethod(this, [this] {
                    orderTabs(before, box, after);
                }, Qt::QueuedConnection);
            }

            return false;
        }

    private:
        QDialogButtonBox *box;
        QList<QWidget *> before;
        QList<QWidget *> after;
};
}

void tabThroughButtons(const QList<QWidget *> &before, QDialogButtonBox *box, const QList<QWidget *> &after)
{
    orderTabs(before, box, after);
    box->installEventFilter(new TabReorder(before, box, after));
}
