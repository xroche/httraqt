// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QComboBox>
#include <QFile>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTextCursor>
#include "httraqt.h"
#include "LogDialog.h"

int MessageBox::exec(void *, const QString &, const QString &, int)
{
    return 0;
}

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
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

    const QString lines = "a Debug: d\nb Info: i\nc Error: e";
    expect(filterLog(lines, 0) == lines, "show all");
    expect(filterLog(lines, 1) == "b Info: i\nc Error: e", "hide debug");
    expect(filterLog(lines, 2) == "a Debug: d\nc Error: e", "hide infos");
    expect(filterLog(lines, 3) == "c Error: e", "hide both");

    QTemporaryDir dir;
    const QString log = dir.path() + "/hts-log.txt";
    append(log, "one Info: x\r\ntwo Debug: y\nthr");
    LogDialog dialog(dir.path(), true, nullptr);
    QPlainTextEdit *text = dialog.findChild<QPlainTextEdit *>();
    QComboBox *filter = dialog.findChild<QComboBox *>();
    QPushButton *switchButton = nullptr;

    for (QPushButton *b : dialog.findChildren<QPushButton *>()) {
        if (b->text() == cTranslator::translate(_VIEWERRLOG)) {
            switchButton = b;
        }
    }

    expect(text->toPlainText() == "one Info: x\ntwo Debug: y", "no error log shows the log, without a partial line");
    expect(switchButton != nullptr && !switchButton->isEnabled(), "no error log to switch to");

    append(log, "ee\n");
    dialog.readMore();
    expect(text->toPlainText() == "one Info: x\ntwo Debug: y\nthree", "the rest of a line shows once it ends");

    append(log, "fo");
    dialog.readMore();
    filter->setCurrentIndex(1);
    expect(text->toPlainText() == "one Info: x\nthree", "the filter reloads the file");
    append(log, "ur\n");
    dialog.readMore();
    append(log, "five Debug: q\n");
    dialog.readMore();
    expect(text->toPlainText() == "one Info: x\nthree\nfour", "a reload drops the old partial line, and hidden lines add nothing");

    append(dir.path() + "/hts-err.txt", "bad Error: z\n");
    filter->setCurrentIndex(0);
    expect(switchButton->isEnabled(), "an error log can be shown");
    switchButton->click();
    expect(text->toPlainText() == "bad Error: z" && dialog.windowTitle() == cTranslator::translate(_VIEWERRLOG),
           "the switch shows the error log");
    switchButton->click();
    expect(text->toPlainText().startsWith("one Info: x"), "and back");

    QLineEdit *find = dialog.findChild<QLineEdit *>();
    find->setText("THREE");
    emit find->returnPressed();
    expect(text->textCursor().selectedText() == "three", "find ignores case");
    text->moveCursor(QTextCursor::End);
    emit find->returnPressed();
    expect(text->textCursor().selectedText() == "three", "find wraps to the top");

    if (failures == 0) {
        std::printf("logdialog: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
