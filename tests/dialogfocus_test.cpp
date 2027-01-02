// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Checks where the small dialogs put the focus, which button Enter presses, and that destructive questions default to No.

#include <functional>
#include <QAbstractButton>
#include <QAccessible>
#include <QApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include "check.h"
#include "httraqt.h"
#include "usersettings.h"
#include "AboutDialog.h"
#include "BuildStringDialog.h"
#include "InsertUrlDialog.h"
#include "OptionsTab.h"

namespace
{
HTTraQt *app;
std::function<void(QDialog *)> onDialog;
bool handled = false;

// Runs SHOW, which opens a modal dialog, and the poll timer in main() calls CHECK once it is up.
void withDialog(const std::function<void()> &show, const std::function<void(QDialog *)> &check, const char *what)
{
    handled = false;
    onDialog = check;
    show();
    expect(handled, what);
}

QString focusName(QDialog *d)
{
    return d->focusWidget() == nullptr ? QStringLiteral("nothing") : d->focusWidget()->objectName();
}

// The stored default depth, which no question here may overwrite.
const QString storedDepth = QStringLiteral("7");

// Expects D to default to No, or to Cancel beside a verb, then presses Enter.
void expectDefaultsToNo(QDialog *d, const char *what)
{
    QMessageBox *box = qobject_cast<QMessageBox *>(d);
    expect(box != nullptr, what);

    if (box == nullptr) {
        d->reject();
        return;
    }

    QAbstractButton *no = box->button(QMessageBox::No) != nullptr ? box->button(QMessageBox::No) : box->button(QMessageBox::Cancel);
    expect(no != nullptr && box->defaultButton() == no && d->focusWidget() == no, what);
    QTest::keyClick(d->focusWidget(), Qt::Key_Return);
}

int profileDepth()
{
    int value = 0;
    app->GetProfile("Depth", value);
    return value;
}

void checkDestructiveQuestions(const QString &work)
{
    QFile whtt(work + "/site.whtt");
    expect(QDir().mkpath(work + "/site/hts-cache") && whtt.open(QIODevice::WriteOnly), "a project to delete is made");
    whtt.close();
    app->currentProject.clear();
    withDialog([&whtt] {
        app->deleteProjectPath(whtt.fileName());
    }, [](QDialog * d) {
        QMessageBox *box = qobject_cast<QMessageBox *>(d);
        expect(box != nullptr && box->buttons().size() == 2 && box->button(QMessageBox::Yes) == nullptr, "Delete project asks with a verb, not Yes");
        expect(box != nullptr && box->buttons().size() == 2 && box->buttons().first()->text().contains('&')
               && box->buttons().last()->text().contains('&'), "Delete project's buttons have Alt letters");
        expectDefaultsToNo(d, "Delete project defaults to Cancel");
    }, "Delete project asks");
    expect(QFile::exists(whtt.fileName()) && QDir(work + "/site/hts-cache").exists(), "Enter keeps the project");

    app->SetProfile("Depth", 5);
    withDialog([] {
        QMetaObject::invokeMethod(app, "loadDefaultOptions");
    }, [](QDialog * d) {
        expectDefaultsToNo(d, "Load default options defaults to No");
    }, "Load default options asks");
    expect(profileDepth() == 5, "Enter keeps the options");

    withDialog([] {
        QMetaObject::invokeMethod(app, "resetToDefault");
    }, [](QDialog * d) {
        expectDefaultsToNo(d, "Reset to default options defaults to No");
    }, "Reset to default options asks");
    expect(profileDepth() == 5 && userSettings().value("Depth").toString() == storedDepth, "Enter keeps the options and the defaults");

    withDialog([] {
        QMetaObject::invokeMethod(app, "saveDefaultOptions");
    }, [](QDialog * d) {
        expectDefaultsToNo(d, "Save default options defaults to No");
    }, "Save default options asks");
    expect(userSettings().value("Depth").toString() == storedDepth, "Enter keeps the stored defaults");

    // Logging in again loses nothing, so Yes stays the default.
    bool relogin = false;
    withDialog([&relogin] {
        relogin = app->askRelogin(QUrl("https://www.example.com/login"));
    }, [](QDialog * d) {
        QTest::keyClick(d->focusWidget(), Qt::Key_Return);
    }, "the relogin question opens");
    expect(relogin, "Enter answers Yes to the relogin question");
}

void checkWordsBoxes()
{
    bool answer = true;
    withDialog([&answer] {
        answer = MessageBox::askWords(app, "q", "above", "word", "below");
    }, [](QDialog * d) {
        QDialogButtonBox *buttons = d->findChild<QDialogButtonBox *>();
        QPushButton *no = buttons == nullptr ? nullptr : buttons->button(QDialogButtonBox::No);
        expect(no != nullptr && no->isDefault() && d->focusWidget() == no,
               qPrintable("the words question focuses No, not " + focusName(d)));
        QTest::keyClick(d->focusWidget(), Qt::Key_Return);
    }, "the words question opens");
    expect(!answer, "Enter answers No to the words question");

    answer = true;
    withDialog([&answer] {
        answer = MessageBox::askWords(app, "q", "above", "word", "below");
    }, [](QDialog * d) {
        QWidget *list = d->findChild<QWidget *>("wordList");
        expect(list != nullptr, "the words question has a word list");
        expect(list != nullptr && keyboardSelects(qobject_cast<QPlainTextEdit *>(list)), "the keyboard moves a caret in the word list");

        if (list != nullptr) {
            list->setFocus();
            QTest::keyClick(list, Qt::Key_Return);
        } else {
            d->reject();
        }
    }, "the words question opens again");
    expect(!answer, "Enter in the word list answers No");

    struct WordsText {
        QString above, below, said;
    };

    for (const auto &[above, below, said] : {WordsText {" above ", " below ", "above\nbelow"}, {" ", "below", "below"}, {"above", "", "above"}}) {
        withDialog([above = above, below = below] {
            MessageBox::askWords(app, "q", above, "word", below);
        }, [said = said](QDialog * d) {
            QAccessibleInterface *box = QAccessible::queryAccessibleInterface(d);
            QAccessibleInterface *list = QAccessible::queryAccessibleInterface(d->findChild<QWidget *>("wordList"));
            expect(box->text(QAccessible::Description) == said, qPrintable("the words box describes itself as its text: " + box->text(QAccessible::Description)));
            expect(list->text(QAccessible::Name) == said.section('\n', 0, 0), qPrintable("the word list is named by the first text: " + list->text(QAccessible::Name)));
            d->reject();
        }, "the words question opens for its screen reader text");
    }

    answer = true;
    withDialog([&answer] {
        answer = MessageBox::confirmWords(app, "q", "above", "word", "Act");
    }, [](QDialog * d) {
        QDialogButtonBox *buttons = d->findChild<QDialogButtonBox *>();
        QPushButton *cancel = buttons == nullptr ? nullptr : buttons->button(QDialogButtonBox::Cancel);
        expect(cancel != nullptr && cancel->isDefault() && d->focusWidget() == cancel && buttons->buttons().size() == 2,
               qPrintable("the words confirmation focuses Cancel, not " + focusName(d)));
        QTest::keyClick(d->focusWidget(), Qt::Key_Return);
    }, "the words confirmation opens");
    expect(!answer, "Enter answers Cancel to the words confirmation");

    withDialog([&answer] {
        answer = MessageBox::confirmWords(app, "q", "above", "word", "Act");
    }, [](QDialog * d) {
        QDialogButtonBox *buttons = d->findChild<QDialogButtonBox *>();
        QList<QAbstractButton *> act = buttons == nullptr ? QList<QAbstractButton *>() : buttons->buttons();
        act.removeAll(buttons == nullptr ? nullptr : buttons->button(QDialogButtonBox::Cancel));
        expect(act.size() == 1 && QString(act.first()->text()).remove('&') == "Act", "the words confirmation has the verb");

        if (act.size() == 1) {
            act.first()->click();
        } else {
            d->reject();
        }
    }, "the words confirmation opens again");
    expect(answer, "the verb answers yes");

    withDialog([] {
        MessageBox::execWords(app, "e", "refused: %1", "word");
    }, [](QDialog * d) {
        QDialogButtonBox *buttons = d->findChild<QDialogButtonBox *>();
        QPushButton *ok = buttons == nullptr ? nullptr : buttons->button(QDialogButtonBox::Ok);
        expect(ok != nullptr && ok->isDefault() && d->focusWidget() == ok,
               qPrintable("the words error focuses OK, not " + focusName(d)));
        QTest::keyClick(d->focusWidget(), Qt::Key_Return);
    }, "the words error opens");
}

void checkBuildString()
{
    BuildStringDialog build(app, "%h%p/%n.%t");
    int result = -1;
    withDialog([&build, &result] {
        result = build.exec();
    }, [&build](QDialog * d) {
        expect(d->focusWidget() == build.lineEdit && build.lineEdit->selectedText() == "%h%p/%n.%t",
               qPrintable("the structure dialog selects its text, focus is on " + focusName(d)));
        QStringList order;

        for (int i = 0; i < 3; i++) {
            order << focusName(d);
            QTest::keyClick(d->focusWidget(), Qt::Key_Tab);
        }

        expect(order == QStringList({"lineEdit", "okButton", "pushButton"}) && d->focusWidget() == build.lineEdit,
               qPrintable("Tab goes text, OK, Cancel, got " + order.join(", ") + ", " + focusName(d)));
        QTest::keyClick(build.lineEdit, Qt::Key_Return);
    }, "the structure dialog opens");
    expect(result == QDialog::Accepted, "Enter in the structure field presses OK");
}

void checkAbout()
{
    withDialog([] {
        QMetaObject::invokeMethod(app, "about");
    }, [](QDialog * d) {
        AboutDialog *about = qobject_cast<AboutDialog *>(d);
        expect(about != nullptr && d->focusWidget() == about->pushButton,
               qPrintable("About focuses Close, not " + focusName(d)));
        expect(about != nullptr && (about->label->textInteractionFlags() & Qt::LinksAccessibleByKeyboard)
               && (about->label_3->textInteractionFlags() & Qt::LinksAccessibleByKeyboard), "Tab reaches the About links");
        QScrollArea *scroll = d->findChild<QScrollArea *>();
        expect(scroll != nullptr && scroll->focusPolicy() == Qt::NoFocus, "Tab skips the About scroll area");
        // LinkLabel selects a link only on a Tab focus-in, which an inactive dialog never gets.
        d->activateWindow();
        expect(QTest::qWaitFor([d] { return d->isActiveWindow(); }), "About is the active window");
        QStringList stops;

        for (Qt::Key key : {Qt::Key_Tab, Qt::Key_Tab, Qt::Key_Backtab, Qt::Key_Backtab, Qt::Key_Backtab}) {
            QTest::keyClick(d->focusWidget(), key);
            QLabel *links = qobject_cast<QLabel *>(d->focusWidget());
            stops << focusName(d) + (links != nullptr ? "=" + links->selectedText() : QString());
        }

        const QStringList expected{"bannerButton", "label=https://www.httrack.com", "bannerButton", "pushButton",
                                   "label_3=Report bugs or mistakes in the program"};
        expect(stops == expected, qPrintable("Tab enters the About links on a link: " + stops.join(", ")));
        d->reject();
    }, "About opens");
}

// Checks that Add URL stays open on a wrong address.
void checkInsertUrl()
{
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);
    tab->textEdit->clear();
    withDialog([tab] {
        QMetaObject::invokeMethod(tab, "onAddURL");
    }, [](QDialog *d) {
        InsertUrlDialog *u = qobject_cast<InsertUrlDialog *>(d);

        expect(u != nullptr, "Add URL opens its dialog");

        if (u == nullptr) {
            d->reject();
            return;
        }

        expect(!u->labelError->isVisibleTo(u), "the address message starts hidden");
        u->label1234->setText("[::1");
        QTest::keyClick(u->label1234, Qt::Key_Return);
        QTest::qWait(100);
        expect(u->isVisible(), "a wrong address keeps the dialog open");
        expect(u->labelError->isVisibleTo(u) && u->labelError->text() == QString(cTranslator::translate(_NOT_URL)).arg("[::1"), "a wrong address shows why");
        expect(u->label1234->accessibleDescription() == u->labelError->text(), "screen readers get the message on the field");
        expect(focusName(u) == "label1234" && u->label1234->text() == "[::1" && u->label1234->selectedText() == "[::1",
               "the wrong address stays in the field, selected");
        QTest::keyClicks(u->label1234, "x");
        expect(!u->labelError->isVisibleTo(u) && u->label1234->accessibleDescription().isEmpty(), "typing hides the message");
        u->label1234->setText("[::1");
        QTest::mouseClick(u->label1, Qt::LeftButton);
        expect(focusName(u) == "label1234", "after a click on OK, the focus goes back to the wrong address");
        u->label1234->setText("www.example.com/");
        QTest::keyClick(u->label1234, Qt::Key_Return);
        expect(!u->isVisible(), "a good address closes the dialog");
    }, "Add URL asks");
    expect(tab->textEdit->toPlainText() == "www.example.com/\n", "only the good address is added");
}

// Checks that an address of spaces closes the dialog with nothing added, as before.
void checkBlankUrl()
{
    OptionsTab *tab = static_cast<OptionsTab *>(app->widgets[2]);
    tab->textEdit->clear();
    withDialog([tab] {
        QMetaObject::invokeMethod(tab, "onAddURL");
    }, [](QDialog *d) {
        InsertUrlDialog *u = qobject_cast<InsertUrlDialog *>(d);
        expect(u != nullptr, "Add URL opens its dialog again");

        if (u == nullptr) {
            d->reject();
            return;
        }

        u->label1234->setText("  ");
        QTest::keyClick(u->label1234, Qt::Key_Return);
        QTest::qWait(100);
        expect(!u->isVisible(), "an address of spaces closes the dialog");

        if (u->isVisible()) {
            u->reject();
        }
    }, "Add URL asks again");
    expect(tab->textEdit->toPlainText().isEmpty(), "an address of spaces adds nothing");
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    {
        QSettings s = userSettings();
        s.setValue("Depth", storedDepth);
    }
    QTemporaryDir work;
    app = new HTTraQt(0, Qt::Window);
    app->show();

    // A modal dialog runs its own event loop, so only a timer reaches it.
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &poll, [] {
        QDialog *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());

        if (d != nullptr && d->isVisible() && onDialog) {
            const std::function<void(QDialog *)> check = onDialog;
            onDialog = nullptr;
            handled = true;
            check(d);
        }
    });
    poll.start(50);

    checkDestructiveQuestions(work.path());
    checkWordsBoxes();
    checkBuildString();
    checkAbout();
    checkInsertUrl();
    checkBlankUrl();

    if (failures == 0) {
        std::printf("dialogfocus: all checks passed\n");
    }

    return exitCode();
}
