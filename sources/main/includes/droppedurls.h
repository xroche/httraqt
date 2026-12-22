// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef DROPPEDURLS_H
#define DROPPEDURLS_H

#include <functional>
#include <QObject>
#include <QStringList>

class QMimeData;

/// The addresses a drag carries, one per item. A local file becomes a file:// URL,
/// and an Internet shortcut (.url) becomes the address it points to.
/// Plain text gives its non-blank lines. Returns an empty list for anything else.
QStringList droppedUrls(const QMimeData *mime);

/// Takes the drops of addresses on the widget it filters, and passes them to a callback.
/// With @p urlsOnly, a text-only drag is left to the widget.
class UrlDropFilter : public QObject
{
    public:
        UrlDropFilter(QObject *parent, bool urlsOnly, std::function<void(const QStringList &)> onDrop);
        /// Should a drop be taken now? Unset means always.
        std::function<bool()> enabled;
    protected:
        bool eventFilter(QObject *watched, QEvent *event) override;
    private:
        bool takes(const QMimeData *mime) const;
        bool urlsOnly;
        std::function<void(const QStringList &)> onDrop;
};

#endif
