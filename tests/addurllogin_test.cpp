// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QLineEdit>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "InsertUrlDialog.h"
#include "OptionsTab.h"

static int failures = 0;
static QStringList boxes;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [] {
        QWidget *w = QApplication::activeModalWidget();

        if (InsertUrlDialog *d = qobject_cast<InsertUrlDialog *>(w)) {
            d->label1233->setText("john.doe");
            d->label1232->setText("pw");
            d->label1234->setText("www.example.com/");
            d->onOk();
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w)) {
            boxes << m->text();
            m->accept();
        }
    });
    answer.start(50);

    tab->textEdit->clear();
    expect(QMetaObject::invokeMethod(tab, "onAddURL"), "Add URL slot");
    expect(boxes.isEmpty(), "Add URL takes a login with a dot");
    expect(tab->textEdit->toPlainText() == "http://john%2edoe:pw@www.example.com/\n", "Add URL puts the login before the host");

    if (failures == 0) {
        std::printf("addurllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
