// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A URL list file goes to the engine as -%L only, and Next accepts it with an empty address box.
// With no list file, Next on an empty box focuses it and shows a message, not a dialog.

#include <cstdio>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QBoxLayout>
#include <QDialog>
#include <QLabel>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkCookie>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "OptionsTab.h"
#include "loginbundle.h"
#include "check.h"
#include "testdir.h"

static QStringList boxes;
static QString pick;

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    const QString base = testDir() + "/urllist-base";
    QDir(base).removeRecursively();
    QDir().mkpath(base + "/p");
    const QString list = base + "/list.txt";
    QFile f(list);
    expect(f.open(QIODevice::WriteOnly) && f.write("http://127.0.0.1:9/fromlist\n") > 0, "list file");
    f.close();

    HTTraQt *app = new HTTraQt(0, Qt::Window);
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [] {
        QWidget *w = QApplication::activeModalWidget();

        if (QFileDialog *d = qobject_cast<QFileDialog *>(w)) {
            // selectFile() does not reach getOpenFileName() offscreen, but typing the name does.
            if (pick.isEmpty()) {
                d->reject();
                return;
            }

            if (QLineEdit *e = d->findChild<QLineEdit *>("fileNameEdit")) {
                e->setText(pick);
            }

            QMetaObject::invokeMethod(d, "accept");
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w)) {
            boxes << m->text();
            m->accept();
        } else if (QPlainTextEdit *words = w != nullptr ? w->findChild<QPlainTextEdit *>("wordList") : nullptr) {
            boxes << w->findChild<QLabel *>("wordsAbove")->text() + "\n" + words->toPlainText();
            static_cast<QDialog *>(w)->accept();
        }
    });
    answer.start(50);

    tab->textEdit->setPlainText("http://127.0.0.1:9/typed\n");
    pick = list;
    expect(QMetaObject::invokeMethod(tab, "onURLList"), "browse slot");
    expect(tab->label1286->text() == list, "Browse fills the list field");
    expect(tab->textEdit->toPlainText() == "http://127.0.0.1:9/typed\n", "Browse leaves the address box alone");

    pick.clear();
    expect(QMetaObject::invokeMethod(tab, "onURLList"), "browse slot, cancelled");
    expect(tab->label1286->text() == list, "a cancelled Browse keeps the list field");

    tab->textEdit->clear();
    app->currentWorkDir = base;
    app->currentProject = "p";
    tab->label1286->clear();
    app->activatePage(2);
    tab->textEdit->setPlainText(" \n\t\n");
    tab->comboAction->setFocus();
    expect(app->focusWidget() != tab->textEdit, "the address box has no focus before Next");
    expect(tab->textEdit->accessibleDescription().isEmpty(), "the box has no description before Next");
    app->activatePage(3);
    expect(app->currentTab == 2 && boxes.isEmpty(), "Next refuses an empty box with no list file, and no dialog");
    expect(app->focusWidget() == tab->textEdit, "Next puts the focus in the empty address box");
    const QString why = tab->translate(_URL_EMPTY);
    QLabel *message = tab->findChild<QLabel *>("labelUrlError");
    expect(message, "the message label exists");
    expect(!message->isHidden() && message->text() == why, "Next shows why under the box");
    expect(tab->textEdit->accessibleDescription() == why, "the message is the box's accessible description");
    bool under = false;

    for (QBoxLayout *column : tab->findChildren<QBoxLayout *>()) {
        const int box = column->indexOf(tab->textEdit);
        under = under || (box >= 0 && column->indexOf(message) == box + 1);
    }

    expect(under, "the message sits right under the box");

    tab->textEdit->insertPlainText("h");
    expect(message->isHidden() && tab->textEdit->accessibleDescription().isEmpty(),
           "typing in the box hides the message");
    tab->textEdit->setPlainText("https://a/\nhttps://\n");
    tab->textEdit->clearFocus();
    app->activatePage(3);
    expect(app->currentTab == 2 && boxes == QStringList{QString(tab->translate(_ADDRESS_REFUSED)).replace("\n%1", "\nhttps://")} && message->isHidden(),
           "a wrong address keeps its own dialog, which names it");
    const QTextCursor picked = tab->textEdit->textCursor();
    expect(picked.selectionStart() == 11 && picked.selectedText() == "https://" && tab->textEdit->window()->focusWidget() == tab->textEdit,
           "the wrong address, not the same text in line 1, is selected and has the focus");
    boxes.clear();
    tab->textEdit->clear();
    app->activatePage(3);
    expect(app->currentTab == 2 && !message->isHidden() && tab->textEdit->accessibleDescription() == why,
           "Next on the emptied box shows it again");

    QTemporaryDir langDir;
    QFile catalog(langDir.filePath("x.txt"));
    expect(catalog.open(QIODevice::WriteOnly) && catalog.write(why.toUtf8() + "\nXX\n") > 0, "catalog");
    catalog.close();
    tab->loadTranslation(catalog.fileName());
    tab->translateTab();
    expect(message->text() == "XX" && tab->textEdit->accessibleDescription() == "XX",
           "a language switch translates the shown message and its description");
    tab->loadTranslation(langDir.filePath("missing.txt"));
    tab->translateTab();

    boxes.clear();
    tab->label1286->setText(" " + list + " ");
    expect(message->isHidden() && tab->textEdit->accessibleDescription().isEmpty(),
           "a list file hides the message");
    tab->translateTab();
    expect(tab->textEdit->accessibleDescription().isEmpty(), "a language switch leaves out a hidden message");
    app->currentTab = 2;
    app->activatePage(3);
    expect(app->currentTab == 3 && boxes.isEmpty() && message->isHidden(), "Next accepts a list file with an empty box");

    const QStringList args = app->engineArguments(0);
    expect(args.count("-%L") == 1 && args.indexOf("-%L") + 1 < args.size() && args[args.indexOf("-%L") + 1] == list,
           "the engine gets the list file once");
    expect(!args.join(' ').contains("fromlist"), "the engine does not get the list's addresses as arguments");

    QString stored;
    app->GetProfile("CurrentURLList", stored);
    expect(stored == list, "the list path is stored without its spaces");

    // A held login for a host the list names is written, so the login reader opened the trimmed path.
    QFile named(list);
    expect(named.open(QIODevice::Append) && named.write("https://www.example.com/#httrack-bundle=example.com\n") > 0,
           "list names a login");
    named.close();
    LoginBundle login;
    login.name = "example.com";
    login.url = "https://www.example.com/";
    login.hosts = "www.example.com";
    app->holdLogin(login);
    app->writeLoginBundles();
    expect(QFile::exists(base + "/p/example.com.hts") && !QFileInfo::exists(base + "/p/hts-bundles"),
           "the login the list names is written into the project folder");
    // The engine reads bundles from its -O folder, as WinHTTrack's do.
    app->bundleDir = base + "/p";
    const QStringList engineArgs = app->engineArguments(0);
    app->bundleDir.clear();
    expect(!engineArgs.contains("--bundle-dir") && engineArgs.contains(base + "/p/"), "the engine gets no --bundle-dir");

    tab->label1286->clear();
    tab->textEdit->setPlainText("http://127.0.0.1:9/typed\n");
    app->currentTab = 2;
    app->activatePage(3);
    expect(app->currentTab == 3 && !app->engineArguments(0).contains("-%L"), "an emptied list field drops the file");

    if (failures == 0) {
        std::printf("urllist: all tests passed\n");
    }

    return exitCode();
}
