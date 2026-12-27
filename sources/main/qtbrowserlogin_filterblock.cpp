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

/// Returns the window that W is a child of, or null.
QWidget *parentWindow(const QWidget *w)
{
    return w->parentWidget() != nullptr ? w->parentWidget()->window() : nullptr;
}

/// Returns the windows that window modality blocks for LOGIN, a child of TOP: TOP, and every visible window whose
/// chain of parent windows meets TOP's.
QList<QWidget *> blockedWindows(QWidget *top, const QWidget *login)
{
    QList<QWidget *> chain;

    for (QWidget *w = top; w != nullptr; w = parentWindow(w)) {
        chain << w;
    }

    QList<QWidget *> blocked = {top};

    for (QWidget *t : QApplication::topLevelWidgets()) {
        if (t == top || t == login || !t->isVisible() || t->windowHandle() == nullptr) {
            continue;
        }

        for (QWidget *w = t; w != nullptr; w = parentWindow(w)) {
            if (chain.contains(w)) {
                blocked << t;
                break;
            }
        }
    }

    return blocked;
}

/// Eats the input and shortcuts of the blocked windows, menu bars included.
class ParentBlocker : public QObject
{
    public:
        ParentBlocker(QWidget *top, QWidget *login) : QObject(login)
        {
            for (QWidget *w : blockedWindows(top, login)) {
                windows << w;
            }
        }

        ~ParentBlocker() override
        {
            for (const QPointer<QWindow> &h : handles) {
                if (!h.isNull()) {
                    h->removeEventFilter(this);
                }
            }

            qApp->removeEventFilter(this);
        }

        void start()
        {
            if (started) {
                return;
            }

            started = true;

            for (const QPointer<QWidget> &w : windows) {
                if (!w.isNull() && w->windowHandle() != nullptr) {
                    handles << w->windowHandle();
                    w->windowHandle()->installEventFilter(this);
                }
            }

            qApp->installEventFilter(this);
        }

    protected:
        bool eventFilter(QObject *o, QEvent *e) override
        {
            const bool handle = isHandle(o);

            // A shortcut belongs to its owner, except on a blocked native window itself.
            if (!handle && (e->type() == QEvent::Shortcut || e->type() == QEvent::ShortcutOverride)) {
                return parentShortcut(o, e);
            }

            // The user may not close a blocked window or its tool windows, but the host still may.
            if (e->type() == QEvent::Close && e->spontaneous() && o->isWidgetType() && blocks(o)) {
                e->ignore();
                return true;
            }

            // The widgets too, as a platform may deliver input to them past their window.
            if (!handle && !(o->isWidgetType() && blocks(o))) {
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
        /// Is O the native window of a blocked window?
        bool isHandle(const QObject *o) const
        {
            for (const QPointer<QWindow> &h : handles) {
                if (h.data() == o) {
                    return true;
                }
            }

            return false;
        }

        /// Does O belong to a blocked window? An object belongs to its nearest widget, and a menu to the widget it
        /// opens from.
        bool blocks(QObject *o) const
        {
            while (o != nullptr && !o->isWidgetType()) {
                o = o->parent();
            }

            QWidget *w = static_cast<QWidget *>(o);

            while (qobject_cast<QMenu *>(w) != nullptr && w->parentWidget() != nullptr) {
                w = w->parentWidget();
            }

            // A floating dock, toolbar or tool window is part of its parent, but any other window is its own.
            while (w != nullptr) {
                for (const QPointer<QWidget> &b : windows) {
                    if (b.data() == w->window()) {
                        return true;
                    }
                }

                if (w->window()->windowType() != Qt::Tool) {
                    return false;
                }

                w = w->window()->parentWidget();
            }

            return false;
        }

        /// Is E on O a blocked shortcut? An accepted ShortcutOverride sends the key on, to the blocked window.
        bool parentShortcut(QObject *o, QEvent *e)
        {
            // Known limits: a QShortcut on a blocked QWindow still fires, and an action shared with another window is blocked there too.
            bool owned = blocks(o);

            if (QAction *a = qobject_cast<QAction *>(o)) {
                for (QObject *w : a->associatedObjects()) {
                    owned = owned || blocks(w);
                }
            }

            if (owned) {
                e->accept();
            }

            return owned;
        }

        QList<QPointer<QWidget>> windows;
        QList<QPointer<QWindow>> handles;
        bool started = false;
};

}

QObject *recordParentBlock(QWidget *top, QWidget *login)
{
    return new ParentBlocker(top, login);
}

void startParentBlock(QObject *blocker)
{
    static_cast<ParentBlocker *>(blocker)->start();
}
