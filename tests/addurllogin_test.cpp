// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QApplication>
#include <QLineEdit>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "InsertUrlDialog.h"
#include "OptionsTab.h"

static int failures = 0;
static QStringList boxes;
static QString login = "john.doe";
static QString typed = "www.example.com/";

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
            d->label1233->setText(login);
            d->label1232->setText("pw");
            d->label1234->setText(typed);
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

    // "http://" is a label beside the field, as in WinHTTrack.
    InsertUrlDialog *fresh = new InsertUrlDialog(app);
    expect(fresh->label1234->text().isEmpty() && fresh->labelScheme->text() == "http://", "the URL field starts empty");
    delete fresh;

    const struct {
        QString typed, expected;
    } adds[] = {{"http://www.a.com/", "www.a.com/\n"}, {"https://b.com/", "https://b.com/\n"}, {"", ""}, {"http://", ""},
        {"http://192.168.1.1:8080/", "192.168.1.1:8080/\n"}, {"http://[::1]:8080/", "[::1]:8080/\n"}};
    // No login, so the address goes in as typed.
    login.clear();

    for (const auto &a : adds) {
        typed = a.typed;
        tab->textEdit->clear();
        QMetaObject::invokeMethod(tab, "onAddURL");

        if (tab->textEdit->toPlainText() != a.expected) {
            std::printf("FAIL: Add URL with \"%s\" gives \"%s\"\n", qPrintable(a.typed), qPrintable(tab->textEdit->toPlainText()));
            failures++;
        }
    }

    expect(boxes.isEmpty(), "Add URL shows no error");

    QTemporaryDir dir;
    QFile catalog(dir.filePath("Test.txt"));
    expect(catalog.open(QIODevice::WriteOnly), "write the catalog");
    catalog.write("LANGUAGE_NAME\nTest\nInsert URL\nInserer une URL\nURL:\nAdresse :\n");
    catalog.close();
    cTranslator tr;
    expect(tr.loadTranslation(catalog.fileName()), "load the catalog");
    fresh = new InsertUrlDialog(app);
    expect(fresh->windowTitle() == "Inserer une URL" && fresh->label1223->text() == "Adresse :", "the title and label are translated");
    delete fresh;

    if (failures == 0) {
        std::printf("addurllogin: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
