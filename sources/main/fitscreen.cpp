// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "fitscreen.h"

#include <QCoreApplication>
#include <QLayout>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QTimer>
#include <functional>

static QSize availableFor(const QWidget *top)
{
    // The title bar and borders are known once the window is shown.
    return top->screen()->availableGeometry().size() - (top->frameGeometry().size() - top->size());
}

// Each layout pass can post a request to the next parent, so flush a few before reading the window's minimum.
static void settleLayout(QWidget *top)
{
    for (int i = 0; i < 4; i++) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        top->layout()->activate();
    }
}

QScrollArea *wrapInScrollArea(QWidget *content)
{
    QWidget *parent = content->parentWidget();
    // No parent yet: a new child of a splitter would be added to it.
    QScrollArea *area = new QScrollArea();
    area->setObjectName(content->objectName() + "Scroll");
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);

    if (QSplitter *split = qobject_cast<QSplitter *>(parent)) {
        split->replaceWidget(split->indexOf(content), area);
    } else if (parent->layout() != nullptr) {
        delete parent->layout()->replaceWidget(content, area, Qt::FindChildrenRecursively);
    }

    area->setWidget(content);
    content->show();
    return area;
}

void fitScrollArea(QScrollArea *area, const QSize &avail)
{
    QWidget *content = area->widget();
    QWidget *top = area->window();
    const int frame = 2 * area->frameWidth();
    // Like the layout's own minimum, but without measuring wrapped text at the narrowest width.
    const QSizePolicy policy = content->sizePolicy();
    QSize need = content->minimumSizeHint();

    if (!(policy.horizontalPolicy() & QSizePolicy::ShrinkFlag)) {
        need.setWidth(qMax(need.width(), content->sizeHint().width()));
    }

    if (!(policy.verticalPolicy() & QSizePolicy::ShrinkFlag)) {
        need.setHeight(qMax(need.height(), content->sizeHint().height()));
    }

    // The area gives wrapped content its preferred height, so ask for that much.
    if (content->hasHeightForWidth()) {
        need.setHeight(qMax(need.height(), content->heightForWidth(qMax(need.width(), area->width() - frame))));
    }

    need = need.expandedTo(content->minimumSize()) + QSize(frame, frame);

    // Setting the minimum can grow the window, so remember the size it had.
    const QSize start = top->size();
    area->setMinimumSize(need);
    settleLayout(top);
    QSize over = top->minimumSizeHint() - avail;

    // A capped side brings a scroll bar, which must not take the room the other side needs.
    if (over.height() > 0 || over.width() > 0) {
        need += QSize(over.height() > 0 ? area->verticalScrollBar()->sizeHint().width() : 0,
                      over.width() > 0 ? area->horizontalScrollBar()->sizeHint().height() : 0);
        area->setMinimumSize(need);
        settleLayout(top);
        over = top->minimumSizeHint() - avail;
    }

    area->setMinimumSize(qMax(0, need.width() - qMax(0, over.width())), qMax(0, need.height() - qMax(0, over.height())));
    settleLayout(top);
    // Keep a width the user chose, even past the screen, but never let the height leave it.
    const QSize min = top->minimumSizeHint();
    const int width = start.width() >= min.width() ? start.width() : qMin(min.width(), avail.width());
    top->resize(width, qMin(qMax(start.height(), min.height()), avail.height()));
}

// A window that grew must not push its buttons off the screen.
static void keepOnScreen(QWidget *top)
{
    const QRect avail = top->screen()->availableGeometry();
    QRect frame = top->frameGeometry();
    frame.moveRight(qMin(frame.right(), avail.right()));
    frame.moveBottom(qMin(frame.bottom(), avail.bottom()));
    frame.moveLeft(qMax(frame.left(), avail.left()));
    frame.moveTop(qMax(frame.top(), avail.top()));
    top->move(frame.topLeft());
}

// Sizes and the window frame are not known before the window is shown, so run @p fit once it is.
static void whenShown(QWidget *top, QObject *context, const std::function<void()> &fit)
{
    auto run = [top, fit]() {
        if (top->isVisible()) {
            fit();
            keepOnScreen(top);
        }
    };

    if (top->isVisible()) {
        run();
    } else {
        QTimer::singleShot(0, context, run);
    }
}

void fitScrollArea(QScrollArea *area)
{
    whenShown(area->window(), area, [area]() {
        fitScrollArea(area, availableFor(area->window()));
    });
}

void fitWindow(QWidget *top)
{
    whenShown(top, top, [top]() {
        fitWindow(top, availableFor(top));
    });
}

void fitWindow(QWidget *top, const QSize &avail)
{
    top->layout()->activate();
    QSize s = top->size().expandedTo(top->sizeHint());

    if (top->hasHeightForWidth()) {
        while (top->heightForWidth(s.width()) > avail.height() && s.width() < avail.width()) {
            s.setWidth(qMin(avail.width(), s.width() * 5 / 4));
        }

        s.setHeight(qMax(s.height(), top->heightForWidth(s.width())));
    }

    top->resize(s.boundedTo(avail));
}
