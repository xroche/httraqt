// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QShortcut>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>

#include "includes/LogDialog.h"
#include "includes/mnemonic.h"
#include "includes/translator.h"

// The most bytes one refresh reads, so a large log loads without freezing the window.
static const qint64 readChunk = 1 << 20;

QStringList filterLog(const QString &text, int hide)
{
    QStringList kept;

    for (const QString &line : text.split('\n')) {
        // The engine writes "HH:MM:SS<tab>Type: <tab>message", so match the type field, not the message.
        const QString type = line.section('\t', 1, 1);

        if (!((hide & HideDebug) && type.startsWith("Debug:")) && !((hide & HideInfo) && type.startsWith("Info:"))) {
            kept << line;
        }
    }

    return kept;
}

LogDialog::LogDialog(const QString &logDir, bool errorsOnly, QWidget *parent)
    : QDialog(parent), dir(logDir), errors(errorsOnly)
{
    filter = new QComboBox(this);
    filter->addItems(cTranslator::translatedList(_LOG_FILTER_LIST));
    QLabel *filterLabel = new QLabel(cTranslator::translate(_LOG_FILTER_NAME), this);
    filterLabel->setBuddy(filter); // Readers on Linux and macOS name a combo by its value, so it needs a label.
    findText = new QLineEdit(this);
    findText->setToolTip(cTranslator::translate(_FIND_TIP));
    findText->setAccessibleName(cTranslator::translate(_FIND_TIP));
    QPushButton *findButton = new QPushButton(cTranslator::translate(_FIND), this);
    switchButton = new QPushButton(this);
    switchButton->setToolTip(cTranslator::translate(_SWITCH_LOG_TIP));
    text = new QPlainTextEdit(this);
    text->setReadOnly(true);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard); // a caret shows the focus
    text->setAccessibleName(cTranslator::translate(_LOG));
    text->setLineWrapMode(QPlainTextEdit::NoWrap);
    text->setMinimumSize(640, 400);
    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->button(QDialogButtonBox::Close)->setText(cTranslator::translate(_CLOSE));
    buttons->button(QDialogButtonBox::Close)->setToolTip(cTranslator::translate(_CLOSE_LOG_TIP));

    QHBoxLayout *show = new QHBoxLayout(); // The filter gets its own row, because a long translated label made the window too wide.
    show->addWidget(filterLabel);
    show->addWidget(filter);
    show->addStretch(1);
    QHBoxLayout *top = new QHBoxLayout();
    top->addWidget(findText, 1);
    top->addWidget(findButton);
    top->addWidget(switchButton);
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(show);
    layout->addLayout(top);
    layout->addWidget(text);
    layout->addWidget(buttons);

    connect(filter, &QComboBox::currentIndexChanged, this, &LogDialog::reload);
    connect(findButton, &QPushButton::clicked, this, &LogDialog::findNext);
    QShortcut *findKey = new QShortcut(QKeySequence::Find, this);
    connect(findKey, &QShortcut::activated, this, [this] {
        findText->setFocus(Qt::ShortcutFocusReason);
        findText->selectAll();
    });
    QShortcut *findNextKey = new QShortcut(this);
    QList<QKeySequence> findNextKeys = QKeySequence::keyBindings(QKeySequence::FindNext);

    // macOS binds only Cmd+G, and a duplicate F3 would make the shortcut ambiguous.
    if (!findNextKeys.contains(QKeySequence(Qt::Key_F3))) {
        findNextKeys << QKeySequence(Qt::Key_F3);
    }

    findNextKey->setKeys(findNextKeys);
    connect(findNextKey, &QShortcut::activated, this, &LogDialog::findNext);
    connect(switchButton, &QPushButton::clicked, this, &LogDialog::switchLog);
    connect(buttons, &QDialogButtonBox::rejected, this, &LogDialog::reject);
    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &LogDialog::readMore);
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
    const bool opened = file.open(QIODevice::ReadOnly);
    partial.clear();
    text->clear();
    setWindowTitle(cTranslator::translate(errors ? _VIEWERRLOG : _VIEW_LOG));
    switchButton->setText(cTranslator::translate(errors ? _VIEW_LOG : _VIEWERRLOG));
    switchButton->setEnabled(hasErrors);
    giveMnemonics({this});

    if (opened) {
        readMore();
    }
}

void LogDialog::readMore()
{
    // A new mirror recreates the logs, so a shorter file on disk is a new one.
    if (!file.isOpen() || QFileInfo(file.fileName()).size() < file.pos()) {
        reload();
        return;
    }

    partial += file.read(readChunk);
    const int end = partial.lastIndexOf('\n');

    if (end < 0) {
        return;
    }

    // On Windows the engine's text-mode stream ends each line with "\r\r\n".
    const QString lines = QString::fromUtf8(partial.left(end)).remove('\r');
    partial.remove(0, end + 1);
    const QStringList shown = filterLog(lines, filter->currentIndex()); // the combo order is the hide bits

    if (shown.isEmpty()) {
        return;
    }

    QScrollBar *const scroll = text->verticalScrollBar();
    const bool atEnd = scroll->value() == scroll->maximum();
    // Appending moves a cursor that ends at the end of the text, so keep the find selection by hand.
    const int anchor = text->textCursor().anchor();
    const int position = text->textCursor().position();
    text->appendPlainText(shown.join('\n'));
    QTextCursor after = text->textCursor();
    after.setPosition(anchor);
    after.setPosition(position, QTextCursor::KeepAnchor);
    const int view = scroll->value();
    text->setTextCursor(after);
    scroll->setValue(view);

    if (atEnd) {
        scroll->setValue(scroll->maximum());
    }
}

void LogDialog::showLog(bool errorsOnly)
{
    errors = errorsOnly;
    reload();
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

    // At the end, search again from the top.
    text->moveCursor(QTextCursor::Start);
    (void) text->find(what);
}
