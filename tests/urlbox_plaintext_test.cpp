// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QClipboard>
#include <QLineEdit>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "InsertUrlDialog.h"
#include "OptionsTab.h"

static int failures = 0;

static void expect(OptionsTab *tab, const QString &want, const char *what, const QString &first)
{
    const QString got = tab->textEdit->toPlainText();

    if (got != want) {
        std::printf("FAIL: %s after \"%s\" gives \"%s\"\n", what, qPrintable(first), qPrintable(got));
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
            d->label1234->setText("b/");
            d->onOk();
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w)) {
            std::printf("FAIL: unexpected message \"%s\"\n", qPrintable(m->text()));
            failures++;
            m->accept();
        }
    });
    answer.start(50);

    // A tag or an entity on the first line must not turn the box into rich text.
    for (const QString first : {
                "http://a/<b>x</b>", "http://a/?q=&lt;"
            }) {
        tab->textEdit->setPlainText(first + "\n\nb/\n");
        expect(tab, first + "\nb/\n", "removing a blank line", first);

        tab->textEdit->setPlainText(first + "\n");
        QMetaObject::invokeMethod(tab, "onAddURL");
        expect(tab, first + "\nb/\n", "Add URL", first);

        tab->textEdit->setPlainText(first + "\n");
        QApplication::clipboard()->setText("b/");
        QMetaObject::invokeMethod(tab, "onCaptureUrl");
        expect(tab, first + "\nb/\n", "Capture URL", first);
    }

    if (failures == 0) {
        std::printf("urlbox_plaintext: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
