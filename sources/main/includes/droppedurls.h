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
/// Plain text gives its words. Returns an empty list for anything else, and for a drag carrying an engine option.
QStringList droppedUrls(const QMimeData *mime);

/// Refuses drags naming a file on another host, because a line edit takes dropped text as typed.
class NetworkDropBlocker : public QObject
{
    public:
        using QObject::QObject;
    protected:
        bool eventFilter(QObject *watched, QEvent *event) override;
};

/// Takes address drops on the watched widget, and passes them to a callback. It refuses a whole drag that carries
/// an engine option, markdown, or a file on another host.
class UrlDropFilter : public QObject
{
    public:
        /// What happens to a drag the filter does not take?
        enum OtherDrags {
            PassOtherDrags,  ///< the widget gets it
            BlockOtherDrags, ///< it is refused, so a text widget never inserts a drop inside a word
        };
        UrlDropFilter(QObject *parent, OtherDrags others, std::function<void(const QStringList &)> onDrop);
        /// Should a drop be taken now? Unset means always.
        std::function<bool()> enabled;
    protected:
        bool eventFilter(QObject *watched, QEvent *event) override;
    private:
        bool takes(const QMimeData *mime) const;
        OtherDrags others;
        std::function<void(const QStringList &)> onDrop;
};

#endif
