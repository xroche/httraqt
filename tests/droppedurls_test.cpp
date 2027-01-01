// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <type_traits>
#include <QDropEvent>
#include <QFile>
#include <QGuiApplication>
#include <QMimeData>
#include <QTemporaryDir>
#include <QUrl>
#include "droppedurls.h"

#include <QElapsedTimer>
#include <QFileInfo>

#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif

static int failures = 0;

static void expect(const QStringList &got, const QStringList &want, const char *what)
{
    if (got != want) {
        std::printf("FAIL: %s: got [%s], want [%s]\n", what, qPrintable(got.join(" | ")), qPrintable(want.join(" | ")));
        failures++;
    }
}

static bool create(const QString &path, const QByteArray &data = QByteArray())
{
    QFile f(path);

    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size()) {
        std::printf("FAIL: cannot create %s\n", qPrintable(path));
        return false;
    }

    return true;
}

// Counts the drag events that get past the filters installed after it, as the widget would.
class Widget : public QObject
{
    public:
        int seen = 0;
    protected:
        bool eventFilter(QObject *, QEvent *e) override
        {
            seen += e->type() == QEvent::DragEnter || e->type() == QEvent::Drop;
            return false;
        }
};

// Sends a drag entering TARGET with MIME, and returns whether a filter accepted it.
static bool enter(QObject *target, QMimeData *mime)
{
    // Newer Qt deprecates the QPoint constructor for one taking QPointF.
    using Pos = std::conditional_t<std::is_constructible_v<QDragEnterEvent, QPointF, Qt::DropActions, const QMimeData *,
          Qt::MouseButtons, Qt::KeyboardModifiers>, QPointF, QPoint>;
    QDragEnterEvent e(Pos(1, 1), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    e.setAccepted(false);
    QCoreApplication::sendEvent(target, &e);
    return e.isAccepted();
}

// Sends a drop of MIME to TARGET, and returns whether a filter took it.
static bool drop(QObject *target, QMimeData *mime)
{
    QDropEvent e(QPointF(1, 1), Qt::CopyAction, mime, Qt::LeftButton, Qt::NoModifier);
    e.setAccepted(false);
    QCoreApplication::sendEvent(target, &e);
    return e.isAccepted();
}

// Does the drop filter refuse @p mime before it reads a file? Windows would send the NTLM hash to the host.
static void refused(QMimeData *mime, const QString &what)
{
    QObject target;
    Widget widget;
    target.installEventFilter(&widget);
    QStringList got;
    UrlDropFilter box(&target, UrlDropFilter::BlockOtherDrags, [&got](const QStringList & u) {
        got = u;
    });
    target.installEventFilter(&box);
    QObject field;
    Widget lineEdit;
    field.installEventFilter(&lineEdit);
    NetworkDropBlocker blocker(&field);
    field.installEventFilter(&blocker);
    QElapsedTimer t;
    t.start();
    expect(droppedUrls(mime), {}, qPrintable(what));

    if (enter(&target, mime) || drop(&target, mime) || !got.isEmpty() || widget.seen != 0
            || enter(&field, mime) || drop(&field, mime) || lineEdit.seen != 0) {
        std::printf("FAIL: a drag is not refused: %s\n", qPrintable(what));
        failures++;
    }

    // A try on a host that never answers lasts seconds.
    if (t.elapsed() > 3000) {
        std::printf("FAIL: %s took %lld ms, so a share was tried\n", qPrintable(what), static_cast<long long>(t.elapsed()));
        failures++;
    }
}

// Windows opens these names over SMB. The loopback admin share shows a read, and 192.0.2.1 never answers.
static void networkDrops(const QString &dir)
{
    QStringList urls = {"file://192.0.2.1/s/x.url", "file:///%3F%3F/UNC/192.0.2.1/s/x.url"};
#ifdef Q_OS_WIN
    const QString host = "localhost/" + dir.left(1) + "$" + dir.mid(2); // C:/x is \\localhost\C$\x
    const QString back = QString(host).replace('/', '\\');

    if (!create(dir + "/live.url", "URL=www.leak.example\r\n")) {
        return;
    }

    urls << "file://" + host + "/live.url" << "file:////" + host + "/live.url" << "file:///%5C%5C" + back + "%5Clive.url"
         << "file:///%5C/" + host + "/live.url" << "file:///%3F%3F/UNC/" + host + "/live.url";
#else
    Q_UNUSED(dir);
#endif

    for (const QString &s : urls) {
        const QUrl u(s);

        // Qt does not read /\\host, so only the refusal is checked there.
        if (s.contains("%5C") && s.contains("localhost") && !QFileInfo::exists(u.toLocalFile())) {
            std::printf("SKIP: Qt does not read %s, so only its refusal is checked\n", qPrintable(u.toLocalFile()));
        } else if (s.contains("localhost") && !QFileInfo::exists(u.toLocalFile())) {
            std::printf("FAIL: Windows does not read %s, so its check proves nothing\n", qPrintable(u.toLocalFile()));
            failures++;
        }

        QMimeData m;
        m.setUrls({u});
        refused(&m, "a shortcut on a share, " + s);
    }

    for (const char *s : {"\\\\192.0.2.1\\s", "//192.0.2.1/s", "\\?\?\\UNC\\192.0.2.1\\s", "\\/192.0.2.1\\s",
                          "/\\192.0.2.1/s", "\\\\192.0.2.1/s/a.url", "file://192.0.2.1/s/x"
                         }) {
        QMimeData m;
        m.setText(s);
        refused(&m, QString("a share in text, ") + s);
    }
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QTemporaryDir dir;
    const QString file = dir.path() + "/a b#c%.html"; // Windows forbids '?' in a file name
    const QString shortcut = dir.path() + "/site.URL";
    const QString empty = dir.path() + "/empty.url";

    if (!create(file) || !create(shortcut, "[InternetShortcut]\r\nIDList=\r\nURL= https://example.com/x?y=1 \r\n")
            || !create(empty)) {
        return 2;
    }

    QMimeData files;
    files.setUrls({QUrl::fromLocalFile(file), QUrl::fromLocalFile(shortcut), QUrl::fromLocalFile(empty),
                   QUrl("https://example.org/p q")
                  });
    files.setText("ignored");
    expect(droppedUrls(&files), {
        QUrl::fromLocalFile(dir.path()).toString(QUrl::FullyEncoded) + "/a%20b%23c%25.html",
        "https://example.com/x?y=1", "https://example.org/p%20q"
    }, "files and links");

    QMimeData text;
    text.setText(" www.a.com \r\n \t \rb.org c.net\n");
    expect(droppedUrls(&text), {"www.a.com", "b.org", "c.net"}, "text words");
    expect(droppedUrls(nullptr), {}, "no data");

    // file:////path names a host on Windows, and Linux reads the same path locally, so both show a skipped file.
    QMimeData remote;
    remote.setUrls({QUrl("file:////" + (shortcut.startsWith('/') ? shortcut.mid(1) : shortcut)),
                    QUrl("file://evil.invalid/share/a.html"), QUrl("file:///%5C%5Cevil.invalid/share/a.html")
                   });
    expect(droppedUrls(&remote), {}, "files on another host");

    const QString netShortcut = dir.path() + "/net.url";
    QMimeData netTarget;
    netTarget.setUrls({QUrl::fromLocalFile(netShortcut)});
    QMimeData netText;
    netText.setText("\\?\?\\UNC\\evil.invalid\\s \\?\?/UNC/evil.invalid/s \\/evil.invalid/s /?\?/UNC/evil.invalid/s file:///%3F%3F/UNC/evil.invalid/s file://evil.invalid/s/x \\\\evil.invalid\\s //evil.invalid/s %20%20file://evil.invalid/s www.ok.com https://ok.example/?u=file://x/y");

    if (create(netShortcut, "URL=file://evil.invalid/share/x\r\n")) {
        expect(droppedUrls(&netTarget), {}, "a shortcut to another host");
    }

    expect(droppedUrls(&netText), {"www.ok.com", "https://ok.example/?u=file://x/y"}, "text naming another host");

    QMimeData optText;
    optText.setText("www.ok.com b.org -P 127.0.0.1:3128");
    expect(droppedUrls(&optText), {}, "text with an engine option");
    QMimeData optBlank;
    optBlank.setText("www.ok.com\v-%L");
    expect(droppedUrls(&optBlank), {}, "an option after a blank the engine splits on");
    const QString optShortcut = dir.path() + "/opt.url";
    QMimeData optTarget;
    optTarget.setUrls({QUrl::fromLocalFile(optShortcut)});

    if (create(optShortcut, "URL=http://ok.example/\xc2\xa0-P 127.0.0.1:3128\r\n")) {
        expect(droppedUrls(&optTarget), {}, "a shortcut with an engine option after a no-break space");
    }

    // The box turns these into blanks.
    for (const char16_t sep : {u'\u00a0', u'\u2028', u'\u2029', u'\ufdd0', u'\ufdd1'}) {
        QMimeData m;
        m.setText("www.ok.com" + QString(QChar(sep)) + "-P x");
        expect(droppedUrls(&m), {}, "an option after a character the box turns into a blank");
        m.setText("www.ok.com" + QString(QChar(sep)) + "b.org");
        expect(droppedUrls(&m), {"www.ok.com", "b.org"}, "words split where the box splits them");
    }

    const QString linked = dir.path() + "/linked.url";
    QMimeData link;
    link.setUrls({QUrl::fromLocalFile(linked)});

    if (QFile::link(shortcut, linked)) {
        expect(droppedUrls(&link), {}, "a linked shortcut");
    }

#ifndef Q_OS_WIN
    const QString fifo = dir.path() + "/fifo.url";
    QMimeData pipe;
    pipe.setUrls({QUrl::fromLocalFile(fifo)});

    if (mkfifo(QFile::encodeName(fifo).constData(), 0600) != 0) {
        std::printf("FAIL: cannot make a FIFO\n");
        failures++;
    }

    expect(droppedUrls(&pipe), {}, "a FIFO is not read"); // opening one would wait for a writer
#endif
    networkDrops(dir.path());
    QMimeData useless;
    useless.setUrls({QUrl::fromLocalFile(empty)});


    QObject target;
    Widget widget;
    target.installEventFilter(&widget);
    QStringList got;
    UrlDropFilter *box = new UrlDropFilter(&target, UrlDropFilter::BlockOtherDrags, [&got](const QStringList & u) {
        got = u;
    });
    target.installEventFilter(box);

    if (!enter(&target, &text) || !drop(&target, &text) || got != droppedUrls(&text) || widget.seen != 0) {
        std::printf("FAIL: a text drag is taken, and the widget does not see it\n");
        failures++;
    }

    QMimeData blanks;
    blanks.setText(" \n");

    if (enter(&target, &blanks) || drop(&target, &blanks) || widget.seen != 0) {
        std::printf("FAIL: a drag with no address is refused, and the widget does not see it\n");
        failures++;
    }

    widget.seen = 0;

    if (!enter(&target, &files) || !drop(&target, &files) || got != droppedUrls(&files) || widget.seen != 0) {
        std::printf("FAIL: a file drag is taken, and the widget does not see it\n");
        failures++;
    }

    QMimeData mixed;
    mixed.setUrls({QUrl::fromLocalFile(file), QUrl("file://evil.invalid/share/a.html")});
    widget.seen = 0;
    got.clear();

    if (enter(&target, &mixed) || drop(&target, &mixed) || !got.isEmpty() || widget.seen != 0) {
        std::printf("FAIL: a drag carrying a file on another host is refused, and the widget does not see it\n");
        failures++;
    }

    QMimeData netWords;
    netWords.setText("www.ok.com %20file://evil.invalid/s");

    if (enter(&target, &netWords) || drop(&target, &netWords) || widget.seen != 0) {
        std::printf("FAIL: a text drag naming another host is refused, and the widget does not see it\n");
        failures++;
    }

    QMimeData optAlone;
    optAlone.setText("-P");
    // The widget would insert the text of a drag whose URLs give nothing.
    QMimeData optBeside;
    optBeside.setUrls({QUrl::fromLocalFile(dir.path() + "/missing.url")});
    optBeside.setText("http://ok.example/ -P 127.0.0.1:3128");
    QMimeData netBeside;
    netBeside.setUrls({QUrl::fromLocalFile(dir.path() + "/missing.url")});
    netBeside.setText("//evil.invalid/s");
    QMimeData netNbsp;
    netNbsp.setText(QString("www.ok.com") + QChar(0xa0) + "//evil.invalid/s");
    QMimeData optUrl;
    optUrl.setUrls({QUrl("-P")});
    expect(droppedUrls(&optUrl), {}, "a URL that is an engine option");
    QMimeData markdown;
    markdown.setData("text/markdown", "http://ok.example/ \\-P 127.0.0.1:3128");
    markdown.setText("http://ok.example/");

    for (QMimeData *m : {&optText, &optAlone, &optTarget, &optBeside, &optUrl, &netBeside, &netNbsp, &markdown}) {
        widget.seen = 0;

        if (enter(&target, m) || drop(&target, m) || widget.seen != 0) {
            std::printf("FAIL: a drag the widget would insert unchecked is refused, case %s\n", qPrintable(m->text()));
            failures++;
        }
    }

    if (enter(&target, &useless) || drop(&target, &useless)) {
        std::printf("FAIL: a drag with no usable address is not taken\n");
        failures++;
    }

    QObject field;
    Widget lineEdit;
    field.installEventFilter(&lineEdit);
    NetworkDropBlocker blocker(&field);
    field.installEventFilter(&blocker);
    QMimeData localText;
    localText.setText("/home/me/websites");

    if (enter(&field, &netWords) || drop(&field, &netWords) || lineEdit.seen != 0) {
        std::printf("FAIL: a path field does not get text naming another host\n");
        failures++;
    }

    enter(&field, &localText);
    drop(&field, &localText);

    if (lineEdit.seen != 2) {
        std::printf("FAIL: a path field does not get a local path\n");
        failures++;
    }

    target.removeEventFilter(box);
    UrlDropFilter page(&target, UrlDropFilter::PassOtherDrags, [&got](const QStringList & u) {
        got = u;
    });
    target.installEventFilter(&page);
    got.clear();

    if (!drop(&target, &text) || got != droppedUrls(&text)) {
        std::printf("FAIL: a text drop is taken on the page\n");
        failures++;
    }

    widget.seen = 0;
    enter(&target, &blanks);
    drop(&target, &blanks);

    if (widget.seen != 2) {
        std::printf("FAIL: on the page, a drag with no address goes on to the widget\n");
        failures++;
    }

    page.enabled = []() {
        return false;
    };
    got.clear();

    if (enter(&target, &files) || drop(&target, &files) || !got.isEmpty()) {
        std::printf("FAIL: a disabled filter takes nothing\n");
        failures++;
    }

    return failures != 0;
}
