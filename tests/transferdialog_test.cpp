// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QPushButton>
#include <QTimer>
#include <QPlainTextEdit>
#include <QProgressBar>
#include "TransferDialog.h"
#include "check.h"

int MessageBox::exec(QWidget *, const QString &, const QString &, QMessageBox::Icon, QMessageBox::StandardButton, const QString &, const QString &)
{
    return 0;
}

static t_StatsBuffer row(unsigned int id, const char *file, qint64 size, qint64 total)
{
    t_StatsBuffer r;
    r.id = id;
    r.file = file;
    r.size = size;
    r.sizeTotal = total;
    r.details = QString("details of ") + file;
    return r;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QVector<t_StatsBuffer> rows = {row(1, "a.html", 0, 0), row(2, "b.png", 50, 200)};
    TransferDialog dialog([&rows]() {
        return rows;
    }, "2", nullptr);
    QComboBox *list = dialog.findChild<QComboBox *>();
    QPlainTextEdit *text = dialog.findChild<QPlainTextEdit *>();
    QProgressBar *bar = dialog.findChild<QProgressBar *>();
    QCheckBox *freeze = dialog.findChild<QCheckBox *>();

    expect(list->count() == 2 && list->currentIndex() == 1, "the clicked transfer is selected");
    expect(text->toPlainText() == "details of b.png" && bar->value() == 25, "its details and progress show");
    expect(keyboardSelects(text), "the keyboard moves a caret in the details");

    int removed = 0;
    QObject::connect(list->model(), &QAbstractItemModel::rowsRemoved, list->model(), [&removed]() {
        removed++;
    });
    rows = {row(1, "a.html", 0, 0), row(2, "b.png", 60, 200)};
    dialog.refresh();
    expect(removed == 0 && bar->value() == 30, "the same transfers keep the list, so an open list stays open");

    rows = {row(3, "c.css", 20, 100), row(2, "b.png", 100, 200)};
    dialog.refresh();
    expect(list->currentIndex() == 1 && list->currentText() == "b.png" && bar->value() == 50,
           "the window follows the transfer when the rows move");

    list->setCurrentIndex(0);
    expect(text->toPlainText() == "details of c.css" && bar->value() == 20, "picking another transfer shows it");

    freeze->setChecked(true);
    rows = {row(2, "b.png", 100, 200)};
    dialog.refresh();
    expect(text->toPlainText() == "details of c.css" && list->count() == 2, "a frozen window does not change");

    freeze->setChecked(false);
    dialog.refresh();
    expect(text->toPlainText() == cTranslator::translate(_TRANSFER_OVER) && list->currentIndex() == -1 && bar->value() == 0,
           "an ended transfer says so");

    rows = {row(4, "d.js", 10, 100)};
    dialog.refresh();
    list->setCurrentIndex(0);
    rows = {row(4, "d.js", 90, 100)};
    QEventLoop wait;
    QTimer::singleShot(400, &wait, &QEventLoop::quit);
    wait.exec();
    expect(bar->value() == 90, "the window refreshes by itself");

    rows = {row(4, "d.js", 90, -1)};
    dialog.refresh();
    expect(bar->maximum() == 0, "an unknown length shows a busy bar");
    rows = {row(4, "d.js", 90, 100)};
    dialog.refresh();
    expect(bar->maximum() == 100 && bar->value() == 90, "a known length shows the percent again");
    rows = {row(4, "d.js", 90, -1)};
    dialog.refresh();
    rows = {};
    dialog.refresh();
    expect(bar->maximum() == 100 && bar->value() == 0, "an ended transfer of unknown length leaves the busy bar");

    dialog.show();
    dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Close)->click();
    expect(dialog.isHidden(), "Close closes the window");

    if (failures == 0) {
        std::printf("transferdialog: all checks passed\n");
    }

    return exitCode();
}
