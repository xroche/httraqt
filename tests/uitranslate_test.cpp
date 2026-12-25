// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// With French loaded, or the catalog named on the command line, no window may still show a .ui text in English.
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
#include <QTextEdit>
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
    {"Info", "the new project page's box, the catalog only has \"Information\""},
    {"Project Options", "the options window's title, no catalog text"},
    {"Reason", "a column of the failed links tab, no catalog text"},
    {"Save as Default", "the options window's button, the catalog only has \"Save default options\""},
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

// Lists the texts @p o shows, each with the key Owner::objectName.property.
static QList<Shown> textsOf(QObject *o, const QString &owner)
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
    } else if (QTextEdit *e = qobject_cast<QTextEdit *>(o)) {
        out << Shown{k + "placeholderText", e->placeholderText()} << Shown{k + "html", e->toPlainText()};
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
    } else if (QAction *a = qobject_cast<QAction *>(o); a != nullptr && !a->associatedObjects().isEmpty()) { // in no menu, never shown
        out << Shown{k + "text", a->text()} << Shown{k + "toolTip", a->toolTip()} << Shown{k + "statusTip", a->statusTip()};
    }

    return out;
}

// Returns the page or dialog around @p o, the nearest HTTraQt class.
static QString ownerOf(QObject *o)
{
    if (o->isWidgetType() && static_cast<QWidget *>(o)->isWindow()) {
        return o->metaObject()->className();
    }

    for (QObject *p = o->parent(); p != nullptr; p = p->parent()) {
        if (p->metaObject()->className()[0] != 'Q') {
            return p->metaObject()->className();
        }
    }

    return o->metaObject()->className();
}

// Checks the texts of @p top and its children, adds the .ui texts it meets to @p seen, and returns one line per failure.
static QStringList checkWindow(QObject *top, const QMap<QString, QString> &ui, const QHash<QString, QString> &pairs,
                               QSet<QString> &seen)
{
    QStringList failures;
    QList<QObject *> all = top->findChildren<QObject *>();
    all.prepend(top);

    for (QObject *o : all) {
        for (const Shown &s : textsOf(o, ownerOf(o))) {
            if (!ui.contains(s.text) || !hasWords(s.text)) {
                continue;
            }

            QString bare = s.text;
            bare.remove('&');

            if (pairs.value(s.text) == s.text || pairs.value(bare) == bare) {
                continue; // the same word in this language
            }

            seen << s.text;

            if (!waitsForKey.contains(s.text)) {
                failures << s.key + " is English: \"" + s.text + "\" (" + ui.value(s.text) + ")";
            }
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

    QHash<QString, QString> pairs;

    for (const LangCatalog &c : std::as_const(app->catalogs)) {
        if (c.fileBase == language) {
            pairs = readEnginePairs(c.engineFile);
        }
    }

    // The checker itself must flag an English .ui text.
    const QMap<QString, QString> probeUi = {{"Find this text", "probe.ui:1"}};
    QSet<QString> probeSeen;
    QLabel other("Another text");
    QLabel english("Find this text");

    if (!checkWindow(&other, probeUi, pairs, probeSeen).isEmpty() || checkWindow(&english, probeUi, pairs, probeSeen).size() != 1) {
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
    QSet<QString> seen;
    QStringList failures;

    for (QWidget *w : windows) {
        failures << checkWindow(w, ui, pairs, seen);
    }

    failures.removeDuplicates();

    for (auto it = waitsForKey.begin(); it != waitsForKey.end(); ++it) {
        if (!seen.contains(it.key())) {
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
