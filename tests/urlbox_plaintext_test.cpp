// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <functional>
#include <type_traits>
#include <QAbstractButton>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QLabel>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QMimeData>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QTest>
#include <QTextCursor>
#include <QTextEdit>
#include <QTimer>
#include "httraqt.h"
#include "InsertUrlDialog.h"
#include "OptionsTab.h"
#include "usersettings.h"

static int failures = 0;
// A case that expects a box sets wantBox, and the box text lands in gotBox.
static bool wantBox = false;
static QString gotBox;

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

    // HTTraQt has no Capture URL feature, so the page must not name it.
    for (QWidget *w : tab->findChildren<QWidget *>()) {
        const QLabel *l = qobject_cast<QLabel *>(w);
        const QAbstractButton *b = qobject_cast<QAbstractButton *>(w);
        const QString text = l ? l->text() : b ? b->text() : QString();

        if (text.contains("Capture URL", Qt::CaseInsensitive)) {
            std::printf("FAIL: %s shows \"%s\"\n", qPrintable(w->objectName()), qPrintable(text));
            failures++;
        }
    }

    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, &answer, [] {
        QWidget *w = QApplication::activeModalWidget();

        if (InsertUrlDialog *d = qobject_cast<InsertUrlDialog *>(w)) {
            d->label1234->setText("b/");
            d->onOk();
        } else if (QMessageBox *m = qobject_cast<QMessageBox *>(w)) {
            if (wantBox) {
                gotBox = m->text();
            } else {
                std::printf("FAIL: unexpected message \"%s\"\n", qPrintable(m->text()));
                failures++;
            }

            m->accept();
        } else if (QPlainTextEdit *words = w != nullptr ? w->findChild<QPlainTextEdit *>("wordList") : nullptr) {
            gotBox = w->findChild<QLabel *>("wordsAbove")->text() + "\n" + words->toPlainText();
            static_cast<QDialog *>(w)->accept();
        }
    });
    answer.start(50);

    // A tag or an entity on the first line must not turn the box into rich text.
    for (const QString first : {
                "http://a/<b>x</b>", "http://a/?q=&lt;"
            }) {
        tab->textEdit->setPlainText(first + "\n\nb/\n");
        tab->testIt();
        expect(tab, first + "\nb/\n", "removing a blank line", first);

        // No final newline: an added URL must still start its own line.
        tab->textEdit->setPlainText(first);
        QMetaObject::invokeMethod(tab, "onAddURL");
        expect(tab, first + "\nb/\n", "Add URL", first);

        tab->textEdit->setPlainText(first);
        QApplication::clipboard()->setText("d/");
        QMetaObject::invokeMethod(tab, "onGetClipboard");
        expect(tab, first + "\nd/\n", "Get from the clipboard", first);

        userSettings().setValue("CurrentUrl", QString(first + "\nc/"));
        app->setMainOptionsToGUI();
        expect(tab, first + "\nc/", "loading the project", first);

        tab->textEdit->clear();
        app->activatePage(2);
        expect(tab, first + "\nc/", "opening the URL page", first);
    }

    const auto expectBox = [app](const std::function<void()> &act, int id, const char *what) {
        wantBox = true;
        gotBox.clear();
        act();
        wantBox = false;

        if (gotBox != app->translate(id)) {
            std::printf("FAIL: %s shows \"%s\"\n", what, qPrintable(gotBox));
            failures++;
        }
    };
    QApplication::clipboard()->clear();
    expectBox([tab] { QMetaObject::invokeMethod(tab, "onGetClipboard"); }, _CLIPBOARD_NO_URL, "an empty clipboard");
    // The engine cannot copy "[::1", and the box names it.
    tab->textEdit->setPlainText("[::1");
    wantBox = true;
    tab->testIt();
    wantBox = false;

    if (gotBox != QString(app->translate(_ADDRESS_REFUSED)).replace("\n%1", "\n[::1")) {
        std::printf("FAIL: a wrong address shows \"%s\"\n", qPrintable(gotBox));
        failures++;
    }

    // Typing several lines keeps the caret where the user types.
    app->activatePage(2);
    tab->textEdit->clear();
    tab->textEdit->setFocus();
    QTest::keyClicks(tab->textEdit, "http://a");
    QTest::keyClick(tab->textEdit, Qt::Key_Return);
    QTest::keyClicks(tab->textEdit, "http://b");
    expect(tab, "http://a\nhttp://b", "typing two lines", "http://a");

    // A drop goes to the end, so "x " cannot make -site an option word.
    const QString site = "http://my-site.example/";
    app->show();
    const auto dropInside = [tab, &site](const QString & text) {
        tab->textEdit->setPlainText(site);
        QTextCursor dash(tab->textEdit->document());
        dash.setPosition(site.indexOf('-'));
        const QPoint at = tab->textEdit->cursorRect(dash).center();

        if (tab->textEdit->cursorForPosition(at).position() != dash.position()) {
            std::printf("FAIL: the drop point is not on the dash\n");
            failures++;
        }

        QMimeData words;
        words.setText(text);
        // Newer Qt deprecates the QPoint constructor for one taking QPointF.
        using Pos = std::conditional_t<std::is_constructible_v<QDragEnterEvent, QPointF, Qt::DropActions,
              const QMimeData *, Qt::MouseButtons, Qt::KeyboardModifiers>, QPointF, QPoint>;
        QDragEnterEvent enter(Pos(at), Qt::CopyAction, &words, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(tab->textEdit->viewport(), &enter);
        QDropEvent drop(QPointF(at), Qt::CopyAction, &words, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(tab->textEdit->viewport(), &drop);
    };
    dropInside("x ");
    expect(tab, site + "\nx\n", "dropping text inside a word", site);
    dropInside(" ");
    expect(tab, site, "dropping a blank inside a word", site);

    if (failures == 0) {
        std::printf("urlbox_plaintext: all tests passed\n");
    }

    return failures == 0 ? 0 : 1;
}
