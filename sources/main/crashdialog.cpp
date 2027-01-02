// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Xavier Roche

#include <QClipboard>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QVBoxLayout>

#include "includes/crashdialog.h"
#include "includes/engineinfo.h"
#include "includes/fitscreen.h"
#include "includes/focusring.h"
#include "includes/mnemonic.h"
#include "includes/translator.h"

namespace
{
// It holds the last shown name. Cleanup only removes crash-*.
const char shownFile[] = "shown";
const int summaryFrames = 8;

// Drops a path up to its last folder separator. Mangled symbols hold none, so folders with spaces go too.
QString baseName(const QString &path)
{
    return path.mid(qMax(path.lastIndexOf('/'), path.lastIndexOf('\\')) + 1);
}

// Drops absolute addresses, of 9 hex digits or more. Shorter values are offsets and stay.
QString withoutAddresses(QString line)
{
    static const QRegularExpression addresses(R"(, address 0x[0-9a-f]+|\[0x[0-9A-Fa-f]+\]|\b0x[0-9A-Fa-f]{9,}\b)");
    static const QRegularExpression spaces(R"(\s+)");
    return line.remove(addresses).replace(spaces, " ").trimmed();
}

QStringList section(const QStringList &lines, const QString &title)
{
    const qsizetype start = lines.indexOf(title);

    if (start < 0) {
        return {};
    }

    QStringList body;

    for (qsizetype i = start + 1; i < lines.size() && !lines[i].endsWith(':'); i++) {
        body << lines[i];
    }

    return body;
}
}

QString takeNewCrashReport(const QString &dir)
{
    const QDir d(dir);
    const QStringList reports = d.entryList({"crash-*.txt"}, QDir::Files, QDir::Name);

    if (reports.isEmpty()) {
        return QString();
    }

    QFile shown(d.filePath(shownFile));
    const QString &newest = reports.last();

    if (shown.open(QIODevice::ReadOnly) && QString::fromUtf8(shown.readAll()).trimmed() >= newest) {
        return QString();
    }

    shown.close();
    QSaveFile mark(d.filePath(shownFile));

    // A report that cannot be marked would come back at every start.
    if (!mark.open(QIODevice::WriteOnly) || mark.write(newest.toUtf8()) < 0 || !mark.commit()) {
        return QString();
    }

    return d.filePath(newest);
}

QString crashSummary(const QString &report)
{
    const QStringList lines = report.split('\n');
    QStringList summary;

    for (const QString &line : lines) {
        if (line.startsWith("Signal: ") || line.startsWith("Exception: ") || line.startsWith("Thread: ")
            || line.startsWith("Engine assertion: ")) {
            // An assertion ends with the engine's source file, whose folders may hold a user name.
            const qsizetype at = line.lastIndexOf(" at ");
            summary << withoutAddresses(line.startsWith("Engine assertion: ") && at > 0 ? line.left(at + 4) + baseName(line.mid(at + 4)) : line);
        }
    }

    // Only Windows reports lack Symbols:.
    QStringList frames = section(lines, "Symbols:");

    if (frames.isEmpty()) {
        frames = section(lines, "Stack:");
    }

    // The frames above the signal trampoline are the handler's own.
    for (qsizetype i = 0; i < frames.size(); i++) {
        if (frames[i].contains("__restore_rt") || frames[i].contains("_sigtramp")) {
            frames = frames.mid(i + 1);
            break;
        }
    }

    int kept = 0;

    for (const QString &frame : std::as_const(frames)) {
        // macOS numbers its frames.
        const QString clean = baseName(withoutAddresses(frame)).remove(QRegularExpression(R"(^\d+ )"));

        // A bare address means nothing without the module list, which a summary leaves out.
        if (clean.isEmpty() || clean.startsWith("0x")) {
            continue;
        }

        summary << clean;

        if (++kept == summaryFrames) {
            break;
        }
    }

    return summary.join('\n');
}

CrashDialog::CrashDialog(const QString &reportPath, const std::function<void(const QUrl &)> &open, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(cTranslator::translate(_CRASH_REPORT));
    QFile file(reportPath);
    QString text;

    if (file.open(QIODevice::ReadOnly)) {
        text = QString::fromUtf8(file.read(1 << 20));
    }

    QLabel *saved = new QLabel(cTranslator::translate(_CRASH_SAVED), this);
    saved->setWordWrap(true);
    QPlainTextEdit *view = new QPlainTextEdit(text, this);
    view->setReadOnly(true);
    // Keyboard and screen reader users read the report with the caret.
    view->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    view->setLineWrapMode(QPlainTextEdit::NoWrap);
    // The fixed font keeps the user's text size.
    QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    fixed.setPointSizeF(view->font().pointSizeF());
    view->setFont(fixed);
    view->setAccessibleName(windowTitle());
    QLabel *warning = new QLabel(cTranslator::translate(_CRASH_WARNING), this);
    warning->setWordWrap(true);
    view->setAccessibleDescription(saved->text() + ' ' + warning->text());

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    QPushButton *close = buttons->button(QDialogButtonBox::Close);
    close->setText(cTranslator::translate(_CLOSE));
    close->setDefault(true);
    QPushButton *copy = buttons->addButton(cTranslator::translate(_COPY_REPORT), QDialogButtonBox::ActionRole);
    QPushButton *folder = buttons->addButton(cTranslator::translate(_OPEN_FOLDER), QDialogButtonBox::ActionRole);
    QPushButton *reportBug = buttons->addButton(cTranslator::translate(_REPORT_A_BUG), QDialogButtonBox::ActionRole);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(copy, &QPushButton::clicked, this, [text]() {
        QGuiApplication::clipboard()->setText(text);
    });
    connect(folder, &QPushButton::clicked, this, [open, reportPath]() {
        open(QUrl::fromLocalFile(QFileInfo(reportPath).absolutePath()));
    });
    connect(reportBug, &QPushButton::clicked, this, [open, text]() {
        open(bugReportUrl(crashSummary(text)));
    });

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(saved);
    layout->addWidget(view, 1);
    layout->addWidget(warning);
    layout->addWidget(buttons);
    tabThroughButtons({view}, buttons, {});
    giveMnemonics({this});
    fitWindow(this);
    view->setFocus();
}
