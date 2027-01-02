// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QDir>
#include <QKeyEvent>
#include <QFile>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyle>
#include <QStyleFactory>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrlQuery>
#include "crashdialog.h"
#include "check.h"

static void write(const QString &path, const QByteArray &text)
{
    QFile f(path);
    expect(f.open(QIODevice::WriteOnly) && f.write(text) == text.size(), "the test can write a file");
}

static QPushButton *button(QDialog &d, const QString &text)
{
    for (QPushButton *b : d.findChildren<QPushButton *>()) {
        if (b->text().remove('&') == text) {
            return b;
        }
    }

    std::printf("no button %s\n", qPrintable(text));
    return nullptr;
}

static void seenOnce()
{
    QTemporaryDir tmp;
    const QString dir = tmp.path();
    expect(takeNewCrashReport(dir).isEmpty(), "an empty folder has no new report");
    expect(takeNewCrashReport(dir + "/missing").isEmpty(), "a missing folder has no new report");
    write(dir + "/crash-20270101-000000-1.txt", "x");
    write(dir + "/crash-20270102-000000-1.txt", "x");
    expect(takeNewCrashReport(dir) == dir + "/crash-20270102-000000-1.txt", "the newest report is new");
    expect(takeNewCrashReport(dir).isEmpty(), "a report shows once");
    write(dir + "/crash-20270103-000000-1.txt", "x");
    expect(takeNewCrashReport(dir) == dir + "/crash-20270103-000000-1.txt", "a later report is new");
    QFile::remove(dir + "/crash-20270103-000000-1.txt");
    expect(takeNewCrashReport(dir).isEmpty(), "an older report stays seen once the newest is gone");

    QTemporaryDir stuck;
    write(stuck.path() + "/crash-20270101-000000-1.txt", "x");
    expect(QDir(stuck.path()).mkdir("shown"), "the test can block the mark");
    expect(takeNewCrashReport(stuck.path()).isEmpty(), "a report that cannot be marked is not shown");
}

static const char linuxReport[] = "HTTraQt 1.4.12, HTTrack engine 3.53\n"
                                  "Signal: 11 (SIGSEGV), code 1, address 0x55d0c0ffee00\n"
                                  "Thread: main\n"
                                  "Engine assertion: len < max at /home/alice/src/htsparse.c:42\n"
                                  "Stack:\n0x55d0c0a01234\n"
                                  "Modules:\n55d0c0a00000-55d0c0b00000 r-xp 00001000 fd:01 7 /home/alice/bin/httraqt\n"
                                  "Symbols:\n"
                                  "/home/alice/bin/httraqt(+0x1234) [0x55d0c0a01234]\n"
                                  "/lib/x86_64-linux-gnu/libc.so.6(+0x3c050) [0x7f3a1c03c050]\n"
                                  "/home/alice/lib/libhttrack.so.2(htsparse+0x99) [0x7f3a1c101099]\n";

static const char macReport[] = "Signal: 11 (SIGSEGV), code 2, address 0x0\n"
                                "Thread: engine\n"
                                "Stack:\n0x0000000100e3f2a4\n"
                                "Modules:\n0x100e30000 /Users/alice/Applications/HTTraQt.app/Contents/MacOS/httraqt\n"
                                "Symbols:\n"
                                "0   httraqt                             0x0000000100e3f000 _ZN11crashreport5writeEv + 20\n"
                                "1   libsystem_platform.dylib            0x000000018d1e2a24 _sigtramp + 56\n"
                                "2   httraqt                             0x0000000100e3f2a4 _ZN12_GLOBAL__N_14segvEv + 20\n";

static const char windowsReport[] = "Exception: 0xc0000005 at httraqt.exe+0x1a2b3\n"
                                    "Thread: main\n"
                                    "Stack:\nhttraqt.exe+0x1a2b3\nKERNEL32.DLL+0x17614\n";

static void summaries()
{
    const QString linux = crashSummary(linuxReport);
    expect(linux.startsWith("Signal: 11 (SIGSEGV), code 1\nThread: main\n"), "Linux: signal and thread come first");
    expect(linux.contains("Engine assertion: len < max at htsparse.c:42"), "Linux: the assertion keeps its file name");
    expect(linux.contains("\nhttraqt(+0x1234)\n"), "Linux: a frame keeps its module and offset");
    expect(linux.contains("\nlibhttrack.so.2(htsparse+0x99)"), "Linux: a frame keeps its symbol");
    expect(!linux.contains("alice") && !linux.contains("/"), "Linux: no folder");
    expect(!linux.contains("0x55") && !linux.contains("0x7f"), "Linux: no absolute address");
    expect(!linux.contains("r-xp"), "Linux: no module list");

    const QString mac = crashSummary(macReport);
    expect(mac == "Signal: 11 (SIGSEGV), code 2\nThread: engine\nhttraqt _ZN12_GLOBAL__N_14segvEv + 20",
           "macOS: the frames above the signal trampoline are left out");

    const QString windows = crashSummary(windowsReport);
    expect(windows == "Exception: 0xc0000005 at httraqt.exe+0x1a2b3\nThread: main\nhttraqt.exe+0x1a2b3\nKERNEL32.DLL+0x17614",
           "Windows: the frames come from Stack:");

    expect(crashSummary("Signal: 6 (SIGABRT), code -6\nThread: main\nStack:\n0x55d0c0a01234\nModules:\nSymbols:\n")
           == "Signal: 6 (SIGABRT), code -6\nThread: main",
           "a report cut before its names gives no frame");
    expect(crashSummary("Thread: main\nStack:\n0x55d0c0a01234\nModules:\n55d0c0a00000-55d0c0b00000 r-xp 0 fd:01 7 /home/alice/bin/httraqt\n")
           == "Thread: main",
           "a report cut in its module list gives no frame");

    QByteArray deep = "Thread: main\nStack:\n";
    QString firstEight = "Thread: main";

    for (int i = 0; i < 30; i++) {
        deep += "httraqt.exe+0x" + QByteArray::number(i, 16) + "\n";
        firstEight += i < 8 ? "\nhttraqt.exe+0x" + QString::number(i, 16) : QString();
    }

    expect(crashSummary(deep) == firstEight, "a summary keeps the first 8 frames");

    expect(crashSummary("Thread: main\n"
                        "Engine assertion: len < max at C:\\Users\\John Smith\\src\\htsparse.c:42\n"
                        "Symbols:\n"
                        "/home/alice smith/My Apps/httraqt(_Z3foov+0x10) [0x55d0aaaa1234]\n"
                        "/home/a(l)ice/lib/libhttrack.so.2(+0x1) [0x7f3a1c101099]\n")
           == "Thread: main\nEngine assertion: len < max at htsparse.c:42\nhttraqt(_Z3foov+0x10)\nlibhttrack.so.2(+0x1)",
           "a folder with a space or a bracket goes too");

    expect(crashSummary("Engine assertion: len < max at C:\\Users\\Bob at Home\\src\\htsparse.c:42\n")
           == "Engine assertion: len < max at htsparse.c:42",
           "a folder with \" at \" goes too");
    expect(crashSummary("Exception: 0xc0000005 at 0x1fff0010\nThread: main\n") == "Exception: 0xc0000005\nThread: main",
           "Windows: a fault outside every module loses its address");
    expect(crashSummary("Thread: main\nSymbols:\n"
                        "3   ???                                 0x0000000000000000 0x0 + 4372722624\n"
                        "4   httraqt                             0x0000000100e3f2a4 main + 20\n")
           == "Thread: main\nhttraqt main + 20",
           "macOS: a frame with no module goes");
}

// Returns the widgets that Tab reaches from @p start, in order, until it comes back.
static QList<QWidget *> tabPath(QDialog &d, QWidget *start)
{
    start->setFocus();
    QList<QWidget *> path;

    for (int i = 0; i < 10 && (path.isEmpty() || path.last() != start); i++) {
        QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QApplication::sendEvent(d.focusWidget(), &tab);
        path << d.focusWidget();
    }

    return path;
}

static void dialog()
{
    QTemporaryDir tmp;
    const QString path = tmp.path() + "/crash-20270101-000000-1.txt";
    write(path, linuxReport);
    QList<QUrl> opened;
    CrashDialog d(path, [&opened](const QUrl &url) {
        opened << url;
    });
    d.show();
    expect(d.windowTitle() == "Crash report", "the title names the report");
    QPlainTextEdit *view = d.findChild<QPlainTextEdit *>();
    expect(view && view->toPlainText() == QString(linuxReport), "the dialog shows the whole report");
    expect(view && view->isReadOnly() && view->accessibleName() == "Crash report", "the report box is read-only and named");
    expect(view && view->accessibleDescription().contains("sent nothing") && view->accessibleDescription().contains("Read it before"),
           "a screen reader hears both notes with the report box");
    expect(view && (view->textInteractionFlags() & Qt::TextSelectableByKeyboard), "the caret moves in the report");
    expect(d.focusWidget() == view, "the report box has the focus");

    QPushButton *copy = button(d, "Copy report");
    QPushButton *folder = button(d, "Open folder");
    QPushButton *reportBug = button(d, "Report a bug");
    QPushButton *close = button(d, "Close");
    expect(copy && folder && reportBug && close, "the dialog has its four buttons");

    if (!copy || !folder || !reportBug || !close) {
        return;
    }

    expect(close->isDefault(), "Enter closes the dialog");
    copy->click();
    expect(QGuiApplication::clipboard()->text() == QString(linuxReport), "Copy report copies the whole report");
    expect(opened.isEmpty(), "Copy report opens nothing");

    folder->click();
    expect(opened.size() == 1 && opened.last() == QUrl::fromLocalFile(tmp.path()), "Open folder opens the report's folder");

    reportBug->click();
    expect(opened.size() == 2, "Report a bug opens one page");

    if (opened.size() == 2) {
        const QUrl issue = opened.last();
        const QString crash = QUrlQuery(issue).queryItemValue("crash", QUrl::FullyDecoded);
        expect(issue.host() == "github.com", "Report a bug opens GitHub");
        expect(crash == crashSummary(linuxReport), "the issue gets the summary");
        expect(!issue.toString().contains("alice"), "the issue gets no folder");
    }

    expect(d.isVisible(), "the buttons keep the dialog open");
    const QList<QWidget *> tabOrder = {copy, folder, reportBug, close, view};
    expect(tabPath(d, view) == tabOrder, "Tab goes through the buttons as shown");
    // On Qt 6.4 a style change makes the button box send Tab back to its first button.
    QStyle *fusion = QStyleFactory::create("Fusion");
    // setStyle() does not take the style. The dialog deletes it after the box, which was made first.
    fusion->setParent(&d);
    d.findChild<QDialogButtonBox *>()->setStyle(fusion);
    QCoreApplication::processEvents();
    expect(tabPath(d, view) == tabOrder, "Tab goes through the buttons as shown after a style change");
    close->click();
    expect(!d.isVisible(), "Close closes the dialog");
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    seenOnce();
    summaries();
    dialog();
    return exitCode();
}
