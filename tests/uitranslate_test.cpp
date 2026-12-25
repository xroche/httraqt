// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// In French, or in the language named on the command line, no window may still show a .ui text in English.
// To fix a failure, set the text through translate(), or list it in waitsForKey.

#include <cstdio>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDirIterator>
#include <QFile>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMenu>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QXmlStreamReader>
#include "httraqt.h"
#include "usersettings.h"
#include "AboutDialog.h"
#include "AcceptDialog.h"
#include "BuildStringDialog.h"
#include "InsertUrlDialog.h"
#include "LinkDialog.h"
#include "LogDialog.h"
#include "OptionsDialog.h"
#include "TransferDialog.h"

// English .ui texts with no catalog key yet, so they stay English in every language.
static const QMap<QString, QString> waitsForKey = {
    {"Failed links", "the progress page's tab, no catalog text"},
    {"Project Options", "the options window's title, no catalog text"},
    {"Reason", "a column of the failed links tab, no catalog text"},
    {"URL", "a column of the failed links tab, the catalog only has \"URL:\""},
};

// Maps each translatable <string> of the .ui files under @p dir to its first file:line.
static QMap<QString, QString> uiStrings(const QString &dir)
{
    QMap<QString, QString> found;
    QDirIterator it(dir, {"*.ui"}, QDir::Files, QDirIterator::Subdirectories);

    while (it.hasNext()) {
        QFile f(it.next());

        if (!f.open(QIODevice::ReadOnly)) {
            continue;
        }

        QXmlStreamReader xml(&f);

        while (!xml.atEnd()) {
            if (xml.readNext() == QXmlStreamReader::StartElement && xml.name() == QLatin1String("string")
                    && xml.attributes().value("notr") != QLatin1String("true")) {
                const QString line = QString::number(xml.lineNumber());
                const QString text = xml.readElementText();

                if (!text.isEmpty() && !found.contains(text)) {
                    found[text] = QDir(dir).relativeFilePath(f.fileName()) + ":" + line;
                }
            }
        }
    }

    return found;
}

// Does @p text hold a word to translate, once URLs, paths and %-patterns are gone?
static bool hasWords(const QString &text)
{
    QString t = text;
    t.remove(QRegularExpression("\\b[a-z]+://\\S*|www\\.\\S*|\\S*[/\\\\]\\S*|%\\w+%?"));
    return t.contains(QRegularExpression("[A-Za-z]{2,}"));
}

struct Shown {
    QString key;
    QString text;
};

// Lists the texts @p o shows, each with the key Owner::objectName.property, and with @p hidden those of a code-made action in no menu, such as the tray's.
static QList<Shown> textsOf(QObject *o, const QString &owner, bool hidden)
{
    const QString k = owner + "::" + (o->objectName().isEmpty() ? QString(o->metaObject()->className()) : o->objectName()) + ".";
    QList<Shown> out;

    if (QWidget *w = qobject_cast<QWidget *>(o)) {
        out << Shown{k + "toolTip", w->toolTip()} << Shown{k + "statusTip", w->statusTip()};

        if (w->isWindow()) {
            out << Shown{k + "windowTitle", w->windowTitle()};
        }
    }

    if (QAbstractButton *b = qobject_cast<QAbstractButton *>(o)) {
        out << Shown{k + "text", b->text()};
    } else if (QLabel *l = qobject_cast<QLabel *>(o)) {
        out << Shown{k + "text", l->text()};
    } else if (QGroupBox *g = qobject_cast<QGroupBox *>(o)) {
        out << Shown{k + "title", g->title()};
    } else if (QLineEdit *e = qobject_cast<QLineEdit *>(o)) {
        out << Shown{k + "placeholderText", e->placeholderText()};
    } else if (QPlainTextEdit *e = qobject_cast<QPlainTextEdit *>(o)) {
        out << Shown{k + "placeholderText", e->placeholderText()};
    } else if (QComboBox *c = qobject_cast<QComboBox *>(o)) {
        for (int i = 0; i < c->count(); i++) {
            out << Shown{k + "item" + QString::number(i), c->itemText(i)};
        }
    } else if (QTabWidget *t = qobject_cast<QTabWidget *>(o)) {
        for (int i = 0; i < t->count(); i++) {
            out << Shown{k + "tab" + QString::number(i), t->tabText(i)};
        }
    } else if (QTreeWidget *t = qobject_cast<QTreeWidget *>(o)) {
        for (int i = 0; i < t->columnCount(); i++) {
            out << Shown{k + "header" + QString::number(i), t->headerItem()->text(i)};
        }
    } else if (QTableWidget *t = qobject_cast<QTableWidget *>(o)) {
        for (int i = 0; i < t->columnCount(); i++) {
            if (QTableWidgetItem *h = t->horizontalHeaderItem(i)) {
                out << Shown{k + "header" + QString::number(i), h->text()};
            }
        }
    } else if (QListWidget *l = qobject_cast<QListWidget *>(o)) {
        for (int i = 0; i < l->count(); i++) {
            out << Shown{k + "item" + QString::number(i), l->item(i)->text()};
        }
    } else if (QMenu *m = qobject_cast<QMenu *>(o)) {
        out << Shown{k + "title", m->title()};
    } else if (QAction *a = qobject_cast<QAction *>(o); a != nullptr && (!a->associatedObjects().isEmpty() || (hidden && a->objectName().isEmpty()))) {
        out << Shown{k + "text", a->text()} << Shown{k + "toolTip", a->toolTip()} << Shown{k + "statusTip", a->statusTip()};
    }

    return out;
}

// Lists the texts of @p top and its children, or with @p ownOnly those of @p top's own window.
static QList<Shown> textsUnder(QObject *top, bool ownOnly, bool hidden)
{
    QList<Shown> out;
    QList<QObject *> all = top->findChildren<QObject *>();
    all.prepend(top);

    for (QObject *o : all) {
        QObject *p = o;

        while (ownOnly && p != top && !(p->isWidgetType() && static_cast<QWidget *>(p)->isWindow())) {
            p = p->parent();
        }

        if (p == top || !ownOnly) {
            out << textsOf(o, top->metaObject()->className(), hidden);
        }
    }

    return out;
}

// After a switch from catalog @p before to @p after, returns one line per text of @p top's window left in English or the old language.
static QStringList checkSwitch(HTTraQt *top, const QHash<QString, QString> &before, const QHash<QString, QString> &after)
{
    QSet<QString> oldTexts;
    QSet<QString> newTexts;

    for (const LangCatalog &c : std::as_const(top->catalogs)) {
        newTexts << c.name; // the language menu
    }

    for (auto it = before.begin(); it != before.end(); ++it) {
        if (after.value(it.key()) != it.key()) {
            oldTexts << it.key() << it.key().section('\t', 0, 0);
        }

        if (it.value() != it.key()) {
            oldTexts << it.value() << it.value().section('\t', 0, 0);
        }
    }

    for (auto it = after.begin(); it != after.end(); ++it) {
        newTexts << it.value() << it.value().section('\t', 0, 0);
    }

    QStringList failures;

    for (const Shown &s : textsUnder(top, true, true)) {
        if (hasWords(s.text) && oldTexts.contains(s.text) && !newTexts.contains(s.text)) {
            failures << s.key + " is still \"" + s.text + "\" after the switch";
        }
    }

    return failures;
}

// Switches @p app to @p language through its language menu, and returns the catalog loaded.
static QHash<QString, QString> switchTo(HTTraQt *app, const QString &language)
{
    for (QAction *a : app->findChildren<QAction *>()) {
        if (a->actionGroup() != nullptr && a->data().toString() == language) {
            a->trigger();
        }
    }

    for (const LangCatalog &c : std::as_const(app->catalogs)) {
        if (c.fileBase == language) {
            return readEnginePairs(c.engineFile);
        }
    }

    return {};
}

// Checks the texts of @p top and its children (see textsUnder), adds the .ui texts it shows in English to @p stillEnglish, and returns one line per failure.
static QStringList checkWindow(QObject *top, const QMap<QString, QString> &ui, const QHash<QString, QString> &catalog,
                               QSet<QString> &stillEnglish, bool ownOnly = false)
{
    QStringList failures;

    for (const Shown &s : textsUnder(top, ownOnly, false)) {
        if (!ui.contains(s.text) || !hasWords(s.text)) {
            continue;
        }

        QString bare = s.text;
        bare.remove('&');

        if (catalog.value(s.text) == s.text || catalog.value(bare) == bare) {
            continue; // the same word in this language
        }

        stillEnglish << s.text;

        if (!waitsForKey.contains(s.text)) {
            failures << s.key + " is English: \"" + s.text + "\" (" + ui.value(s.text) + ")";
        }
    }

    return failures;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication qapp(argc, argv);
    const QString language = argc > 1 ? argv[1] : "Francais";
    QTemporaryDir dir;
    const QMap<QString, QString> ui = uiStrings(UI_SOURCES);

    if (ui.size() < 100) {
        std::printf("FAIL: only %d texts in the .ui files under %s\n", int(ui.size()), UI_SOURCES);
        return 1;
    }

    userSettings().setValue("LANGUAGE", language);
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->initOptions();
    app->setWindowTitle(PROGRAM_NAME); // as main.cpp does

    if (app->currentLang != language) {
        std::printf("FAIL: the GUI language is %s\n", qPrintable(app->currentLang));
        return 1;
    }

    QHash<QString, QString> catalog;

    for (const LangCatalog &c : std::as_const(app->catalogs)) {
        if (c.fileBase == language) {
            catalog = readEnginePairs(c.engineFile);
        }
    }

    // The checker itself must flag an English .ui text.
    const QMap<QString, QString> probeUi = {{"Find this text", "probe.ui:1"}};
    QSet<QString> probeSeen;
    QLabel other("Another text");
    QLabel english("Find this text");

    if (!checkWindow(&other, probeUi, catalog, probeSeen).isEmpty() || checkWindow(&english, probeUi, catalog, probeSeen).size() != 1) {
        std::printf("FAIL: self-test: the checker misses an English text, or flags a text not in the .ui files\n");
        return 1;
    }

    const QList<QWidget *> windows = {
        app,
        new OptionsDialog(app),
        new AcceptDialog(app, {}, QUrl()),
        new BuildStringDialog(app, QString()),
        new AboutDialog(app),
        new InsertUrlDialog(app),
        new LinkDialog("question", {"www.example.com"}, app),
        new LogDialog(dir.path(), false, app),
        new TransferDialog([]() { return QVector<t_StatsBuffer>(); }, QString(), app),
    };
    QSet<QString> stillEnglish;
    QStringList failures;

    for (QWidget *w : windows) {
        failures << checkWindow(w, ui, catalog, stillEnglish);
    }

    // A text set once, rather than on each language switch, stays in the first language.
    const QString startLang = app->currentLang;
    const QString otherLang = startLang == "Deutsch" ? "Francais" : "Deutsch";
    const QHash<QString, QString> otherCatalog = switchTo(app, otherLang);
    QSet<QString> unused;

    if (app->currentLang != otherLang || otherCatalog.isEmpty()) {
        failures << "the language menu did not switch to " + otherLang;
    }

    failures << checkWindow(app, ui, otherCatalog, unused, true) << checkSwitch(app, catalog, otherCatalog);
    switchTo(app, startLang); // the language is saved, and the next test starts in it

    if (app->currentLang != startLang) {
        failures << "the language menu did not switch back to " + startLang;
    }

    failures.removeDuplicates();

    for (auto it = waitsForKey.begin(); it != waitsForKey.end(); ++it) {
        if (!stillEnglish.contains(it.key())) {
            failures << "waitsForKey lists \"" + it.key() + "\", but no window shows it in English";
        }
    }

    for (const QString &f : failures) {
        std::printf("FAIL: %s\n", qPrintable(f));
    }

    if (failures.isEmpty()) {
        std::printf("uitranslate: all passed (%d texts wait for a key)\n", int(waitsForKey.size()));
    }

    return failures.isEmpty() ? 0 : 1;
}
