// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Every button, check box and labelled field of a page or dialog needs its own Alt letter, in each language.

#include <algorithm>
#include <cstdio>
#include <QAbstractButton>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMap>
#include <QMessageBox>
#include <QMenuBar>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTimer>
#include "httraqt.h"
#include "buttonPanel.h"
#include "NewProjTab.h"
#include "OptionsTab.h"
#include "AboutDialog.h"
#include "AcceptDialog.h"
#include "BuildStringDialog.h"
#include "InsertUrlDialog.h"
#include "LinkDialog.h"
#include "LogDialog.h"
#include "OptionsDialog.h"
#include "TransferDialog.h"
#include "altletter.h"

static QStringList failures;
static QString boxName; // the message box to check next
static QMap<QString, QString> *boxTexts = nullptr;

// textOf() and letterAt() copy the product's rule on purpose, so a product change cannot hide here.
static QString textOf(const QWidget *w)
{
    if (const QAbstractButton *b = qobject_cast<const QAbstractButton *>(w)) {
        return b->text();
    }

    if (const QGroupBox *g = qobject_cast<const QGroupBox *>(w)) {
        return g->isCheckable() ? g->title() : QString();
    }

    const QLabel *l = qobject_cast<const QLabel *>(w);
    return l != nullptr && l->buddy() != nullptr ? l->text() : QString();
}

// Would @p w show with @p scope? A page of a stack counts as shown.
static bool shownIn(const QWidget *w, const QWidget *scope)
{
    for (const QWidget *p = w; p != scope; p = p->parentWidget()) {
        if (p->isHidden() && !qobject_cast<const QStackedWidget *>(p->parentWidget())) {
            return false;
        }

        if (qobject_cast<const QComboBox *>(p->parentWidget()) || qobject_cast<const QTabBar *>(p->parentWidget())) {
            return false; // a part of another control
        }
    }

    return true;
}

// Checks that each text of @p items, keyed by name, has one Alt letter that no other text nor @p taken uses.
static void checkLetters(const QList<QPair<QString, QString> > &items, const QStringList &taken)
{
    QMap<QChar, QString> used;
    int count;

    for (const QString &t : taken) {
        const int at = letterAt(t, count);

        if (at >= 0) {
            used[t[at].toUpper()] = "menu \"" + t + "\"";
        }
    }

    for (const QPair<QString, QString> &item : items) {
        const QString &text = item.second;
        const int at = letterAt(text, count);
        const bool hasLetter = std::any_of(text.begin(), text.end(), [](QChar c) { return c.toLower() != c.toUpper(); });

        if (count > 1) {
            failures << item.first + ": two Alt letters in \"" + text + "\"";
        } else if (at < 0 && hasLetter) {
            failures << item.first + ": no Alt letter in \"" + text + "\"";
        } else if (at >= 0 && used.contains(text[at].toUpper())) {
            failures << item.first + ": \"" + text + "\" shares its Alt letter with " + used[text[at].toUpper()];
        } else if (at >= 0) {
            used[text[at].toUpper()] = "\"" + text + "\"";
        }
    }
}

// Checks the controls of @p own and @p shared, which show together, apart from the letters of @p taken, and records their texts.
static void checkControls(const QString &where, const QList<QWidget *> &own, const QList<QWidget *> &shared, const QStringList &taken,
                          QMap<QString, QString> &texts)
{
    QList<QPair<QString, QString> > items;
    int owned = 0;

    for (QWidget *scope : own + shared) {
        for (QWidget *w : QList<QWidget *> {scope} + scope->findChildren<QWidget *>()) {
            const QString text = textOf(w);

            if (!text.isEmpty() && (w == scope || shownIn(w, scope))) {
                const QString key = where + "/" + (w->objectName().isEmpty() ? QString("#%1").arg(items.size()) : w->objectName());
                texts[key] = text;
                items << qMakePair(key, text);
                owned += own.contains(scope) ? 1 : 0;
            }
        }
    }

    // The start page holds only text, and the MIME page only fields without labels.
    if (owned == 0 && where != "page 0" && where != "options/optionsMime") {
        failures << where + ": no control of its own found";
    }

    checkLetters(items, taken);
}

// Checks the menu bar and each of its menus, and records their texts.
static void checkMenus(HTTraQt *app, QMap<QString, QString> &texts)
{
    QList<QPair<QString, QString> > titles;

    for (const QAction *a : app->menuBar()->actions()) {
        titles << qMakePair("menu bar/" + a->text(), a->text());
        texts["menu bar/" + a->text()] = a->text();
        QList<QPair<QString, QString> > items;

        for (const QAction *item : a->menu()->actions()) {
            if (!item->isSeparator()) {
                const QString key = "menu " + a->text() + "/" + item->text();
                items << qMakePair(key, item->text());
                texts[key] = item->text();
            }
        }

        if (items.isEmpty()) {
            failures << "menu " + a->text() + ": no item found";
        }

        checkLetters(items, {});
    }

    checkLetters(titles, {});
}

static void pick(HTTraQt *app, const QString &language)
{
    for (QActionGroup *group : app->findChildren<QActionGroup *>()) {
        for (QAction *a : group->actions()) {
            if (a->data().toString() == language) {
                a->trigger();
                return;
            }
        }
    }

    failures << "no " + language + " entry in the language menu";
}

static QStringList menuTitles(HTTraQt *app)
{
    QStringList menus;

    for (const QAction *a : app->menuBar()->actions()) {
        menus << a->text();
    }

    return menus;
}

// Checks the shown wizard page as it is now, with no page change to letter it again.
static void checkShownPage(HTTraQt *app, const QString &where)
{
    QMap<QString, QString> texts;
    checkControls(where, {app->widgets[app->currentTab]}, {app->buttonsWidget}, menuTitles(app), texts);
}

// Changes texts of the shown project page in ways that letter it again, and checks it.
static void checkNewProjPage(HTTraQt *app)
{
    NewProjTab *tab = app->newProjTab();
    app->activatePage(HTTraQt::NewProjPage);
    tab->comboProjName->setEditText("letters");
    tab->comboProjName->setEditText(QString());
    checkShownPage(app, "project name label after a name change");

    // A label whose only letter is Next's takes it, so Next must keep another.
    const QString next = app->buttonsWidget->nextButton->text();
    int count;
    const int at = letterAt(next, count);

    if (at < 0) {
        failures << "Next has no Alt letter";
        return;
    }

    tab->label01->setText(next.mid(at, 1));
    app->wizardMnemonics();
    checkShownPage(app, "label holding only Next's letter");
    tab->comboProjName->setEditText("letters");
    app->activatePage(HTTraQt::StartPage);
}

// Opens every page and dialog in the current language and checks them.
static QMap<QString, QString> checkAll(HTTraQt *app, const QString &dir)
{
    QMap<QString, QString> texts;
    const QStringList menus = menuTitles(app);
    checkMenus(app, texts);

    app->newProjTab()->comboProjName->setEditText("letters"); // the options page needs a project name
    // The progress page starts a mirror, so it is left out.
    for (int page : {HTTraQt::StartPage, HTTraQt::NewProjPage, HTTraQt::OptionsPage, HTTraQt::ConfirmPage, HTTraQt::FinalPage}) {
        if (page == HTTraQt::ConfirmPage) {
            app->optionsTab()->textEdit->setPlainText("http://example.com/"); // the confirm page needs a URL
        }

        app->activatePage(page);

        if (app->currentTab != page) {
            failures << QString("page %1 does not open").arg(page);
        }

        checkControls(QString("page %1").arg(page), {app->widgets[page]}, {app->buttonsWidget}, menus, texts);
    }

    app->activatePage(HTTraQt::StartPage);

    OptionsDialog options(app);
    const QList<QWidget *> buttons = {options.buttonOk, options.buttonCancel, options.buttonHelp, options.pushDefault};

    for (int i = 0; i < options.gridWidget->count(); i++) {
        if (QWidget *page = options.gridWidget->itemAt(i)->widget()) {
            checkControls("options/" + QString(page->metaObject()->className()), {page}, buttons, {}, texts);
        }
    }

    const QList<QPair<QString, QWidget *> > dialogs = {
        {"about", new AboutDialog(app)},
        {"accept", new AcceptDialog(app, {}, QUrl())},
        {"build", new BuildStringDialog(app, QString())},
        {"addurl", new InsertUrlDialog(app)},
        {"link", new LinkDialog("question", {"www.example.com"}, app)},
        {"log", new LogDialog(dir, false, app)},
        {"transfer", new TransferDialog([]() { return QVector<t_StatsBuffer>(); }, QString(), app)},
    };

    for (const QPair<QString, QWidget *> &d : dialogs) {
        checkControls(d.first, {d.second}, {}, {}, texts);
        delete d.second;
    }

    // Message boxes are modal, so the watch in main() checks them as they show.
    for (const bool words : {false, true}) {
        boxName = words ? "words box" : "message box";
        boxTexts = &texts;

        if (words) {
            MessageBox::askWords(app, "title", "above", "words", "below");
        } else {
            MessageBox::exec(app, "title", "question", QMessageBox::Question);
        }

        if (!boxName.isEmpty()) {
            failures << boxName + ": did not show";
        }
    }

    return texts;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir dir;
    QTimer watch;
    QObject::connect(&watch, &QTimer::timeout, &watch, [] {
        QDialog *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());

        if (box == nullptr) {
            return;
        }

        if (boxName.isEmpty()) {
            const QMessageBox *m = qobject_cast<QMessageBox *>(box);
            failures << "an unexpected dialog shows: " + box->windowTitle() + (m != nullptr ? " " + m->text() : QString());
        } else {
            checkControls(boxName, {box}, {}, {}, *boxTexts);
            boxName.clear();
        }

        box->reject();
    });
    watch.start(50);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->initOptions();
    app->show();

    pick(app, "English");
    const QMap<QString, QString> english = checkAll(app, dir.path());
    app->activatePage(HTTraQt::NewProjPage);
    pick(app, "Russian");
    checkShownPage(app, "page after a language change");
    const QMap<QString, QString> russian = checkAll(app, dir.path());
    pick(app, "English");
    const QMap<QString, QString> again = checkAll(app, dir.path());
    checkNewProjPage(app);
    const int cyrillic = int(std::count_if(russian.begin(), russian.end(), [](const QString &t) {
        return std::any_of(t.begin(), t.end(), [](QChar c) { return c.script() == QChar::Script_Cyrillic; });
    }));

    // A text the state changes, such as the project name label, is left out.
    for (auto it = english.begin(); it != english.end(); ++it) {
        const QString now = again.value(it.key());

        if (now != it.value() && noAlt(now) == noAlt(it.value())) {
            failures << it.key() + ": \"" + it.value() + "\" became \"" + now + "\" after a language round trip";
        }
    }

    // The floors catch a sweep that found nothing, or a Russian pass that stayed English.
    if (english.size() < 100 || russian.size() != english.size() || cyrillic < 200) {
        failures << QString("checked %1 English and %2 Russian controls, %3 in Cyrillic").arg(english.size()).arg(russian.size()).arg(cyrillic);
    }

    for (const QString &f : failures) {
        std::printf("FAIL: %s\n", qPrintable(f));
    }

    if (failures.isEmpty()) {
        std::printf("altletters: all checks passed (%d controls)\n", int(english.size()));
    }

    return failures.isEmpty() ? 0 : 1;
}
