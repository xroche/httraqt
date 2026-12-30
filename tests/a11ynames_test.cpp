// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Every input control a screen reader can reach needs a name, and no two controls of a page may share one.
// A key is Owner::objectName, or Owner::Class#N for a control built in C++ without a name.

#include <algorithm>
#include <cstdio>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QScrollBar>
#include <QSet>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTextEdit>
#include "a11ywindows.h"
#include "altletter.h"

// Controls that need a new translated string to get a name.
static const QSet<QString> nameGaps = {
    "HTTraQt::dirView",
    "LogDialog::QComboBox#1",
};

// Is @p w something the user types in, picks or presses with the keyboard?
static bool isInput(const QWidget *w)
{
    if (w->focusPolicy() == Qt::NoFocus || qobject_cast<const QScrollBar *>(w) || qobject_cast<const QHeaderView *>(w)
            || w->objectName().startsWith("qt_") || qobject_cast<const QAbstractItemView *>(w->parentWidget())) {
        return false;
    }

    for (const QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) {
        if (qobject_cast<const QComboBox *>(p) || qobject_cast<const QAbstractSpinBox *>(p) || qobject_cast<const QTabBar *>(p)) {
            return false; // a part of a control that carries the name
        }
    }

    if (const QGroupBox *g = qobject_cast<const QGroupBox *>(w)) {
        return g->isCheckable();
    }

    return qobject_cast<const QLineEdit *>(w) || qobject_cast<const QAbstractButton *>(w) || qobject_cast<const QComboBox *>(w)
           || qobject_cast<const QAbstractSpinBox *>(w) || qobject_cast<const QAbstractSlider *>(w)
           || qobject_cast<const QAbstractItemView *>(w) || qobject_cast<const QTextEdit *>(w)
           || qobject_cast<const QPlainTextEdit *>(w);
}

// Would @p w show when its owner shows? A page of a stack counts as shown.
static bool shownIn(const QWidget *w, const QWidget *owner)
{
    for (const QWidget *p = w; p != owner; p = p->parentWidget()) {
        if (p->isHidden() && !qobject_cast<const QStackedWidget *>(p->parentWidget())) {
            return false;
        }
    }

    return true;
}

// Returns the name a screen reader gives @p w. A combo box takes its accessibleName, then its label relation,
// because Qt on Linux and macOS reads a combo box's value as its name.
static QString nameOf(QWidget *w)
{
    QAccessibleInterface *iface = QAccessible::queryAccessibleInterface(w);

    if (iface == nullptr) {
        return QString();
    }

    if (!qobject_cast<QComboBox *>(w)) {
        return iface->text(QAccessible::Name).trimmed();
    }

    if (!w->accessibleName().isEmpty()) {
        return w->accessibleName();
    }

    const auto labels = iface->relations(QAccessible::Label);
    return labels.isEmpty() ? QString() : labels.first().first->text(QAccessible::Name).trimmed();
}

// Is @p name the title of a group box around @p w? Qt falls back to that title when a control has no name.
static bool namedByGroup(const QWidget *w, const QString &name)
{
    for (const QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) {
        const QGroupBox *g = qobject_cast<const QGroupBox *>(p);

        if (g != nullptr && !g->title().isEmpty() && QString(g->title()).remove('&').trimmed() == name) {
            return true;
        }
    }

    return false;
}

// Checks every input control of window @p top, adds the keys it finds to @p seen, and returns one line per failure.
static QStringList checkWindow(QWidget *top, QSet<QString> &seen)
{
    QStringList found;
    QMap<QWidget *, QMap<QString, QString>> names; // owner -> name -> first key

    for (const QLabel *l : top->findChildren<QLabel *>()) {
        int letters = 0;

        if (l->buddy() != nullptr && l->buddy()->parentWidget() != l->parentWidget()) {
            found << l->objectName() + ": its buddy has another parent, so Qt cannot take the name from it";
        } else if (l->buddy() == nullptr && letterAt(l->text(), letters) >= 0 && shownIn(l, a11yOwner(l))) {
            found << l->objectName() + ": its Alt key goes nowhere, so give it a buddy";
        }
    }

    for (QWidget *w : top->findChildren<QWidget *>()) {
        QWidget *owner = a11yOwner(w);

        if (w->window() != top || !isInput(w) || !shownIn(w, owner)) {
            continue;
        }

        const QString key = a11yKey(w);
        seen << key;
        const QString name = nameOf(w);

        if (name.isEmpty()) {
            if (!nameGaps.contains(key)) {
                found << key + ": no accessible name, so give its label a buddy or set one from a translated string";
            }

            continue;
        }

        if (std::none_of(name.begin(), name.end(), [](QChar c) { return c.isLetter(); })) {
            found << key + ": its name \"" + name + "\" has no word in it, so set one from a translated string";
        } else if (nameGaps.contains(key)) {
            found << key + ": has a name now, so remove it from nameGaps";
        } else if (namedByGroup(w, name)) {
            found << key + ": its name \"" + name + "\" is its group box title, so give its label a buddy";
        } else if (names[owner].contains(name)) {
            found << key + ": has the same name as " + names[owner][name] + ": \"" + name + "\"";
        } else {
            names[owner][name] = key;
        }
    }

    return found;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QTemporaryDir dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->initOptions();

    QDialog probe;
    QHBoxLayout *row = new QHBoxLayout(&probe);
    QLabel *label = new QLabel("&Name:");
    QLineEdit *named = new QLineEdit; // passes
    named->setObjectName("named");
    label->setBuddy(named);
    QLineEdit *bare = new QLineEdit; // flagged: no name
    bare->setObjectName("bare");
    QComboBox *twin = new QComboBox; // flagged: same name as named
    twin->setObjectName("twin");
    twin->setAccessibleName("Name:");
    QPushButton *blank = new QPushButton; // flagged: no name
    blank->setObjectName("blank");
    QLabel *lost = new QLabel("&Lost:"); // flagged: no buddy for its Alt key
    lost->setObjectName("lost");
    QSpinBox *spin = new QSpinBox; // flagged: no name
    spin->setObjectName("spin");
    QPlainTextEdit *notes = new QPlainTextEdit; // flagged: no name
    notes->setObjectName("notes");
    QLabel *hidden = new QLabel("&Hidden:"); // passes: a hidden label's Alt key is never pressed
    hidden->setObjectName("hidden");
    hidden->hide();
    QPushButton *dots = new QPushButton("..."); // flagged: no word in its name
    dots->setObjectName("dots");
    QWidget *box = new QWidget;
    QLabel *farLabel = new QLabel("Far:", box); // flagged: buddy has another parent
    farLabel->setObjectName("farLabel");
    farLabel->setBuddy(bare);
    QGroupBox *group = new QGroupBox("&Proxy");
    QLineEdit *grouped = new QLineEdit(group); // flagged: named by its group box title
    grouped->setObjectName("grouped");
    new QHBoxLayout(group);
    group->layout()->addWidget(grouped);
    row->addWidget(label);
    row->addWidget(named);
    row->addWidget(bare);
    row->addWidget(twin);
    row->addWidget(blank);
    row->addWidget(lost);
    row->addWidget(spin);
    row->addWidget(notes);
    row->addWidget(hidden);
    row->addWidget(dots);
    row->addWidget(box);
    row->addWidget(group);
    QSet<QString> probeSeen;
    const QStringList probeFailures = checkWindow(&probe, probeSeen);
    const QStringList probeKeys = a11yKeysOf(probeFailures);
    const QStringList wantKeys = {"QDialog::bare", "QDialog::blank", "QDialog::dots", "QDialog::grouped", "QDialog::notes", "QDialog::spin", "QDialog::twin", "farLabel", "lost"};
    const QSet<QString> wantSeen = {"QDialog::named", "QDialog::bare", "QDialog::blank", "QDialog::spin", "QDialog::notes", "QDialog::twin", "QDialog::dots", "QDialog::grouped"};

    if (probeKeys != wantKeys || probeSeen != wantSeen) {
        std::printf("FAIL: self-test: the checker flagged the wrong controls\n");

        for (const QString &f : probeFailures) {
            std::printf("  %s\n", qPrintable(f));
        }

        return 1;
    }

    const QList<QWidget *> windows = a11yWindows(app, dir.path());
    QSet<QString> seen;
    QStringList found;

    for (QWidget *w : windows) {
        found << checkWindow(w, seen);
    }

    for (const QString &key : nameGaps) {
        if (!seen.contains(key)) {
            found << key + ": is listed in nameGaps, but no visible control has this key";
        }
    }

    for (const QString &f : found) {
        std::printf("FAIL: %s\n", qPrintable(f));
    }

    if (found.isEmpty()) {
        std::printf("a11ynames: all checks passed (%d gaps left)\n", int(nameGaps.size()));
    }

    return found.isEmpty() ? 0 : 1;
}
