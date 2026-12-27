// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/qtbrowserlogin_filterblock.h"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QMenu>
#include <QPointer>
#include <QWidget>
#include <QWindow>

namespace
{

/// Does O belong to window TOP? An object belongs to its nearest widget, and a menu to the widget it opens from.
bool ofWindow(QObject *o, const QWidget *top)
{
    while (o != nullptr && !o->isWidgetType()) {
        o = o->parent();
    }

    QWidget *w = static_cast<QWidget *>(o);

    while (qobject_cast<QMenu *>(w) != nullptr && w->parentWidget() != nullptr) {
        w = w->parentWidget();
    }

    // A floating dock, toolbar or tool window is part of its parent, but any other window is its own.
    while (w != nullptr && w->window() != top && w->window()->windowType() == Qt::Tool) {
        w = w->window()->parentWidget();
    }

    return w != nullptr && w->window() == top;
}

/// Eats the input and shortcuts of a parent window, menu bar included.
class ParentBlocker : public QObject
{
    public:
        ParentBlocker(QWidget *top, QWidget *login) : QObject(login), parentWidget(top), parentHandle(top->windowHandle())
        {
            parentHandle->installEventFilter(this);
            qApp->installEventFilter(this);
        }

        ~ParentBlocker() override
        {
            if (!parentHandle.isNull()) {
                parentHandle->removeEventFilter(this);
            }

            qApp->removeEventFilter(this);
        }

    protected:
        bool eventFilter(QObject *o, QEvent *e) override
        {
            // A shortcut belongs to its owner, except on the parent window itself.
            if (o != parentHandle.data() && (e->type() == QEvent::Shortcut || e->type() == QEvent::ShortcutOverride)) {
                return parentShortcut(o, e);
            }

            // The user may not close the parent or its tool windows, but the host still may.
            if (e->type() == QEvent::Close && e->spontaneous() && o->isWidgetType() && ofWindow(o, parentWidget)) {
                e->ignore();
                return true;
            }

            // The widgets too, as a platform may deliver input to them past their window.
            const bool onParent = o == parentHandle.data() || (o->isWidgetType() && ofWindow(o, parentWidget));

            if (!onParent) {
                return false;
            }

            switch (e->type()) {
                case QEvent::MouseButtonPress:
                case QEvent::MouseButtonRelease:
                case QEvent::MouseButtonDblClick:
                case QEvent::MouseMove:
                case QEvent::NonClientAreaMouseButtonPress:
                case QEvent::NonClientAreaMouseButtonRelease:
                case QEvent::NonClientAreaMouseButtonDblClick:
                case QEvent::Wheel:
                case QEvent::KeyPress:
                case QEvent::KeyRelease:
                case QEvent::ShortcutOverride:
                case QEvent::InputMethod:
                case QEvent::DragEnter:
                case QEvent::DragMove:
                case QEvent::Drop:
                case QEvent::NativeGesture:
                case QEvent::Gesture:
                case QEvent::TouchBegin:
                case QEvent::TouchUpdate:
                case QEvent::TouchEnd:
                case QEvent::TouchCancel:
                case QEvent::TabletPress:
                case QEvent::TabletRelease:
                case QEvent::TabletMove:
                case QEvent::ContextMenu:
                    return true;

                default:
                    return false;
            }
        }

    private:
        /// Is E on O a parent shortcut? An accepted ShortcutOverride sends the key on, to the parent window.
        bool parentShortcut(QObject *o, QEvent *e)
        {
            if (parentWidget.isNull()) {
                return false;
            }

            // Known limits: a QShortcut on the parent's QWindow still fires, and an action shared with another window is blocked there too.
            bool owned = ofWindow(o, parentWidget);

            if (QAction *a = qobject_cast<QAction *>(o)) {
                for (QObject *w : a->associatedObjects()) {
                    owned = owned || ofWindow(w, parentWidget);
                }
            }

            if (owned) {
                e->accept();
            }

            return owned;
        }

        QPointer<QWidget> parentWidget;
        QPointer<QWindow> parentHandle;
};

}

void blockParentByFilter(QWidget *top, QWidget *login)
{
    new ParentBlocker(top, login);
}
