// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTest>
#include <QTimer>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTextCursor>
#include "httraqt.h"
#include "LogDialog.h"
#include "check.h"
#include "altletter.h"

int MessageBox::exec(QWidget *, const QString &, const QString &, QMessageBox::Icon, QMessageBox::StandardButton, const QString &, const QString &)
{
    return 0;
}

static void append(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    expect(f.open(QIODevice::Append), "append to a log");
    f.write(bytes);
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    const QString lines = "1\tDebug: \td\n2\tInfo: \ti\n3\tError: \thttp://w/Info:x\n";
    expect(filterLog(lines, 0).join('\n') == lines, "show all, blank last line included");
    expect(filterLog(lines, HideDebug).join('\n') == "2\tInfo: \ti\n3\tError: \thttp://w/Info:x\n", "hide debug");
    expect(filterLog(lines, HideInfo).join('\n') == "1\tDebug: \td\n3\tError: \thttp://w/Info:x\n",
           "hide infos, but not an error whose message says Info:");
    expect(filterLog(lines, HideDebug | HideInfo).join('\n') == "3\tError: \thttp://w/Info:x\n", "hide both");

    QTemporaryDir dir;
    const QString log = dir.path() + "/hts-log.txt";
    LogDialog dialog(dir.path(), true, nullptr);
    QPlainTextEdit *text = dialog.findChild<QPlainTextEdit *>();
    QComboBox *filter = dialog.findChild<QComboBox *>();
    QPushButton *switchButton = nullptr;
    QPushButton *findButton = nullptr;

    for (QPushButton *b : dialog.findChildren<QPushButton *>()) {
        if (noAlt(b->text()) == cTranslator::translate(_VIEWERRLOG)) {
            switchButton = b;
        } else if (noAlt(b->text()) == cTranslator::translate(_FIND)) {
            findButton = b;
        }
    }

    expect(text->toPlainText().isEmpty() && switchButton != nullptr && !switchButton->isEnabled(), "no log yet");
    append(log, "one\tInfo: \tx\r\r\ntwo\tDebug: \ty\nthr");
    dialog.readMore();
    expect(text->toPlainText() == "one\tInfo: \tx\ntwo\tDebug: \ty", "a log created later shows, without CR or a partial line");
    expect(keyboardSelects(text), "the keyboard moves a caret in the log");

    append(log, "ee\n");
    dialog.readMore();
    expect(text->toPlainText() == "one\tInfo: \tx\ntwo\tDebug: \ty\nthree", "the rest of a line shows once it ends");

    append(log, "fo");
    dialog.readMore();
    filter->setCurrentIndex(HideDebug);
    expect(text->toPlainText() == "one\tInfo: \tx\nthree", "the filter reloads the file");
    append(log, "ur\n");
    dialog.readMore();
    append(log, "five\tDebug: \tq\n");
    dialog.readMore();
    expect(text->toPlainText() == "one\tInfo: \tx\nthree\nfour", "a reload drops the old partial line, and hidden lines add nothing");
    append(log, "\n");
    dialog.readMore();
    expect(text->toPlainText() == "one\tInfo: \tx\nthree\nfour\n", "a blank line shows");

    append(dir.path() + "/hts-err.txt", "bad\tError: \tz\n");
    filter->setCurrentIndex(0);
    expect(switchButton->isEnabled(), "an error log can be shown");
    switchButton->click();
    expect(text->toPlainText() == "bad\tError: \tz" && dialog.windowTitle() == cTranslator::translate(_VIEWERRLOG),
           "the switch shows the error log");
    switchButton->click();
    expect(text->toPlainText().startsWith("one\tInfo"), "and back");

    QLineEdit *find = dialog.findChild<QLineEdit *>();
    find->setText("THREE");
    findButton->click();
    expect(text->textCursor().selectedText() == "three", "find ignores case");
    text->moveCursor(QTextCursor::End);
    findButton->click();
    expect(text->textCursor().selectedText() == "three", "find wraps to the top");
    append(log, "six\n");
    dialog.readMore();
    find->setText("six");
    findButton->click();
    text->verticalScrollBar()->setValue(text->verticalScrollBar()->maximum());
    append(log, "seven\n");
    dialog.readMore();
    expect(text->textCursor().selectedText() == "six", "a new line at the end keeps the find selection");
    dialog.readMore();
    expect(text->textCursor().selectedText() == "six", "an idle log keeps the find selection");

    // Rewrite the log as the engine does. On Windows the remove fails while the dialog holds the log open.
    QFile::remove(log);
    QFile rewrite(log);
    expect(rewrite.open(QIODevice::WriteOnly | QIODevice::Truncate), "rewrite the log");
    rewrite.write("new run\n");
    rewrite.close();
    dialog.readMore();
    expect(text->toPlainText() == "new run", "a new mirror's log replaces the old one");

    dialog.show();
    QByteArray many;
    for (int i = 0; i < 500; i++) {
        many += "line\n";
    }
    append(log, many);
    dialog.readMore();
    QScrollBar *scroll = text->verticalScrollBar();
    expect(scroll->maximum() > 0 && scroll->value() == scroll->maximum(), "the window follows the end");
    scroll->setValue(0);
    append(log, "more\n");
    QEventLoop wait;
    QTimer::singleShot(700, &wait, &QEventLoop::quit);
    wait.exec();
    expect(text->toPlainText().endsWith("\nmore") && scroll->value() == 0, "the timer reads, and a scrolled view stays");

    QTemporaryDir enterDir;
    append(enterDir.path() + "/hts-log.txt", "match\nx\nmatch\nmatch\n");
    LogDialog enter(enterDir.path(), false, nullptr);
    enter.show();
    QLineEdit *box = enter.findChild<QLineEdit *>();
    QPlainTextEdit *view = enter.findChild<QPlainTextEdit *>();
    box->setText("match");
    QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(box, &press);
    expect(view->textCursor().selectedText() == "match" && view->textCursor().selectionStart() == 0,
           "Enter in the find box moves one match");
    expect(enter.isVisible(), "Enter in the find box keeps the log viewer open");

    // Ctrl+F goes to the find box, and F3 finds the next match from the box or the log.
    enter.activateWindow();
    expect(QTest::qWaitForWindowActive(&enter), "the log viewer becomes active");
    view->setFocus();
    QTest::keyClick(view, Qt::Key_F, Qt::ControlModifier);
    expect(enter.focusWidget() == box && box->selectedText() == "match", "Ctrl+F focuses the find box and selects its text");
    box->deselect();
    QTest::keyClick(box, Qt::Key_F, Qt::ControlModifier);
    expect(box->selectedText() == "match", "Ctrl+F in the find box selects its text");
    QTest::keyClick(box, Qt::Key_F3);
    expect(view->textCursor().selectionStart() == 8, "F3 in the find box finds the next match");
    view->setFocus();
    QTest::keyClick(view, Qt::Key_F3);
    expect(view->textCursor().selectionStart() == 14, "F3 in the log finds the next match");

    if (failures == 0) {
        std::printf("logdialog: all checks passed\n");
    }

    return exitCode();
}
