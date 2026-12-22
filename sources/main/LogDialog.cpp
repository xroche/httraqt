// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>

#include "includes/LogDialog.h"
#include "includes/translator.h"

// The most bytes one refresh reads, so a large log loads without freezing the window.
static const qint64 readChunk = 1 << 20;

QString filterLog(const QString &text, int hide)
{
    QStringList kept;

    for (const QString &line : text.split('\n')) {
        if (!((hide & 1) && line.contains("Debug:")) && !((hide & 2) && line.contains("Info:"))) {
            kept << line;
        }
    }

    return kept.join('\n');
}

LogDialog::LogDialog(const QString &dir, bool errors, QWidget *parent)
    : QDialog(parent), dir(dir), errors(errors)
{
    filter = new QComboBox(this);
    filter->addItems(cTranslator::translate(_LOG_FILTER_LIST).split('\n'));
    findText = new QLineEdit(this);
    QPushButton *findButton = new QPushButton(cTranslator::translate(_FIND), this);
    switchButton = new QPushButton(this);
    text = new QPlainTextEdit(this);
    text->setReadOnly(true);
    text->setLineWrapMode(QPlainTextEdit::NoWrap);
    text->setMinimumSize(640, 400);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->button(QDialogButtonBox::Close)->setText(cTranslator::translate(_CLOSE));

    QHBoxLayout *top = new QHBoxLayout();
    top->addWidget(filter);
    top->addWidget(findText, 1);
    top->addWidget(findButton);
    top->addWidget(switchButton);
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(text);
    layout->addWidget(buttons);

    connect(filter, SIGNAL(currentIndexChanged(int)), this, SLOT(reload()));
    connect(findText, SIGNAL(returnPressed()), this, SLOT(findNext()));
    connect(findButton, SIGNAL(clicked()), this, SLOT(findNext()));
    connect(switchButton, SIGNAL(clicked()), this, SLOT(switchLog()));
    connect(buttons, SIGNAL(rejected()), this, SLOT(reject()));
    QTimer *timer = new QTimer(this);
    connect(timer, SIGNAL(timeout()), this, SLOT(readMore()));
    timer->start(500);
    reload();
}

void LogDialog::reload()
{
    const QString errName = dir + "/hts-err.txt";
    const bool hasErrors = QFile::exists(errName);

    // As in WinHTTrack, a project without an error log shows its log.
    if (!hasErrors) {
        errors = false;
    }

    file.close();
    file.setFileName(errors ? errName : dir + "/hts-log.txt");
    (void) file.open(QIODevice::ReadOnly);
    partial.clear();
    text->clear();
    setWindowTitle(cTranslator::translate(errors ? _VIEWERRLOG : _VIEW_LOG));
    switchButton->setText(cTranslator::translate(errors ? _VIEW_LOG : _VIEWERRLOG));
    switchButton->setEnabled(hasErrors);
    readMore();
}

void LogDialog::readMore()
{
    if (!file.isOpen()) {
        return;
    }

    partial += file.read(readChunk);
    const int end = partial.lastIndexOf('\n');

    if (end < 0) {
        return;
    }

    const QString lines = QString::fromUtf8(partial.left(end));
    partial.remove(0, end + 1);
    const QString shown = filterLog(lines, filter->currentIndex());

    if (shown.isEmpty() && !lines.isEmpty()) {
        return;
    }

    const bool atEnd = text->verticalScrollBar()->value() == text->verticalScrollBar()->maximum();
    text->appendPlainText(shown);

    if (atEnd) {
        text->moveCursor(QTextCursor::End);
    }
}

void LogDialog::switchLog()
{
    errors = !errors;
    reload();
}

void LogDialog::findNext()
{
    const QString what = findText->text();

    if (what.isEmpty() || text->find(what)) {
        return;
    }

    // Wrap to the top, as a search that reached the end.
    text->moveCursor(QTextCursor::Start);
    (void) text->find(what);
}
