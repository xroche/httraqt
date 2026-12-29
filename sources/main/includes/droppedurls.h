// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#ifndef DROPPEDURLS_H
#define DROPPEDURLS_H

#include <functional>
#include <QObject>
#include <QStringList>

class QMimeData;

/// Returns the addresses a drag carries. A local file becomes a file:// URL,
/// and an Internet shortcut (.url) becomes the address it points to. A file on another host is dropped.
/// Plain text gives its words. Returns an empty list for anything else.
QStringList droppedUrls(const QMimeData *mime);

/// Refuses a drag naming a file on another host on the watched widget. A line edit takes dropped text as typed,
/// so a path field must not get one.
class NetworkDropBlocker : public QObject
{
    public:
        using QObject::QObject;
    protected:
        bool eventFilter(QObject *watched, QEvent *event) override;
};

/// Takes address drops on the watched widget, and passes them to a callback.
class UrlDropFilter : public QObject
{
    public:
        enum Accepts {
            FilesAndLinks, ///< a text-only drag is left to the widget
            FilesLinksAndText,
        };
        UrlDropFilter(QObject *parent, Accepts accepts, std::function<void(const QStringList &)> onDrop);
        /// Should a drop be taken now? Unset means always.
        std::function<bool()> enabled;
    protected:
        bool eventFilter(QObject *watched, QEvent *event) override;
    private:
        bool takes(const QMimeData *mime) const;
        Accepts accepts;
        std::function<void(const QStringList &)> onDrop;
};

#endif
