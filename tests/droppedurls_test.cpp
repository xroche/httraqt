// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDropEvent>
#include <QFile>
#include <QGuiApplication>
#include <QMimeData>
#include <QTemporaryDir>
#include <QUrl>
#include "droppedurls.h"

static int failures = 0;

static void expect(const QStringList &got, const QStringList &want, const char *what)
{
    if (got != want) {
        std::printf("FAIL: %s: got [%s], want [%s]\n", what, qPrintable(got.join(" | ")), qPrintable(want.join(" | ")));
        failures++;
    }
}

// Sends a drop of MIME to TARGET, and returns whether a filter took it.
static bool drop(QObject *target, QMimeData *mime)
{
    QDropEvent e(QPointF(1, 1), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    e.setAccepted(false);
    QCoreApplication::sendEvent(target, &e);
    return e.isAccepted();
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QTemporaryDir dir;
    const QString file = dir.path() + "/a b#c?.html";
    QFile(file).open(QIODevice::WriteOnly);
    const QString shortcut = dir.path() + "/site.URL";
    {
        QFile f(shortcut);
        f.open(QIODevice::WriteOnly);
        f.write("[InternetShortcut]\r\nIDList=\r\nURL=https://example.com/x?y=1\r\n");
    }
    const QString empty = dir.path() + "/empty.url";
    QFile(empty).open(QIODevice::WriteOnly);

    QMimeData files;
    files.setUrls({QUrl::fromLocalFile(file), QUrl::fromLocalFile(shortcut), QUrl::fromLocalFile(empty),
                   QUrl("https://example.org/p q")
                  });
    files.setText("ignored");
    expect(droppedUrls(&files), {
        QUrl::fromLocalFile(dir.path()).toString(QUrl::FullyEncoded) + "/a%20b%23c%3F.html",
        "https://example.com/x?y=1", "https://example.org/p%20q"
    }, "files and links");

    QMimeData text;
    text.setText(" www.a.com \r\n \t \r\nb.org\n");
    expect(droppedUrls(&text), {"www.a.com", "b.org"}, "text lines");
    expect(droppedUrls(nullptr), {}, "no data");

    QObject target;
    QStringList got;
    UrlDropFilter *urlsOnly = new UrlDropFilter(&target, true, [&got](const QStringList & u) {
        got = u;
    });
    target.installEventFilter(urlsOnly);

    if (drop(&target, &text) || !got.isEmpty()) {
        std::printf("FAIL: a text drop is left to the widget\n");
        failures++;
    }

    if (!drop(&target, &files) || got.size() != 3) {
        std::printf("FAIL: a file drop is taken\n");
        failures++;
    }

    target.removeEventFilter(urlsOnly);
    UrlDropFilter any(&target, false, [&got](const QStringList & u) {
        got = u;
    });
    target.installEventFilter(&any);
    got.clear();

    if (!drop(&target, &text) || got != QStringList({"www.a.com", "b.org"})) {
        std::printf("FAIL: a text drop is taken without urlsOnly\n");
        failures++;
    }

    any.enabled = []() {
        return false;
    };
    got.clear();

    if (drop(&target, &files) || !got.isEmpty()) {
        std::printf("FAIL: a disabled filter takes nothing\n");
        failures++;
    }

    return failures != 0;
}
