// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Every page and dialog opens with the focus inside it, and Tab reaches every enabled control without getting stuck.

#include <cstdio>
#include <functional>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QSet>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTest>
#include <QTextEdit>
#include "check.h"
#include "a11ywindows.h"
#include "buttonPanel.h"

// Controls that Tab may miss for now, and why.
static const QMap<QString, QString> keyGaps = {
    {"AboutDialog::label_2", "the clickable banner, which P3 of the WCAG audit makes a button"},
    {"StartTab::label", "the clickable banner, which P3 of the WCAG audit makes a button"},
};

// Reaches the private page switch of HTTraQt.
struct A11yProbe {
    // Shows wizard page @p n as activatePage() does, without entering it.
    static void showPage(HTTraQt *app, int n)
    {
        app->buttonsWidget->onButtons(n);
        app->widgets[n]->show();
        app->focusPage(n);

        for (int i = 0; i < HTTraQt::PageCount; i++) {
            if (i != n) {
                app->widgets[i]->hide();
            }
        }
    }
};

// Returns the control the user sees around @p w: the combo or spin box of its line edit, the view of its viewport.
static QWidget *controlOf(QWidget *w)
{
    QWidget *control = w;

    for (QWidget *p = w; p != nullptr; p = p->parentWidget()) {
        if (qobject_cast<QComboBox *>(p) || qobject_cast<QAbstractSpinBox *>(p)) {
            control = p;
        }
    }

    QAbstractItemView *view = control->parentWidget() ? qobject_cast<QAbstractItemView *>(control->parentWidget()) : nullptr;
    return view != nullptr && view->viewport() == control ? view : control;
}

// Is @p w a control the user acts on, which Tab must reach?
static bool isControl(QWidget *w, QWidget *top)
{
    if (w->window() != top || !w->isVisible() || !w->isEnabled() || controlOf(w) != w || w->objectName().startsWith("qt_")
            || qobject_cast<QScrollBar *>(w)) {
        return false;
    }

    for (const QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) {
        if (qobject_cast<const QAbstractItemView *>(p) || qobject_cast<const QTabBar *>(p)) {
            return false; // the view or tab bar takes the keys for its parts
        }
    }

    if (const QGroupBox *g = qobject_cast<const QGroupBox *>(w)) {
        return g->isCheckable();
    }

    if (w->testAttribute(Qt::WA_SetCursor) && w->cursor().shape() == Qt::PointingHandCursor) {
        return true; // clickable, so the keyboard must reach it too
    }

    if (const QLabel *l = qobject_cast<const QLabel *>(w)) {
        return l->text().contains("<a ", Qt::CaseInsensitive);
    }

    return qobject_cast<QAbstractButton *>(w) || qobject_cast<QLineEdit *>(w) || qobject_cast<QComboBox *>(w)
           || qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QAbstractSlider *>(w) || qobject_cast<QAbstractItemView *>(w)
           || qobject_cast<QTextEdit *>(w) || qobject_cast<QPlainTextEdit *>(w) || qobject_cast<QTabBar *>(w);
}

// Returns what Tab must reach for @p w: an exclusive radio button stands for its group, because arrows move inside it.
static const QObject *stopOf(QWidget *w)
{
    QRadioButton *r = qobject_cast<QRadioButton *>(w);

    if (r == nullptr || !r->autoExclusive()) {
        return w;
    }

    return r->group() != nullptr ? static_cast<const QObject *>(static_cast<QObject *>(r->group())) : r->parentWidget();
}

// How many widgets of @p top can take the focus from Tab?
static int tabStops(QWidget *top)
{
    int n = 0;

    for (QWidget *w : top->findChildren<QWidget *>()) {
        n += w->window() == top && w->isVisible() && w->isEnabled() && (w->focusPolicy() & Qt::TabFocus) && controlOf(w) == w;
    }

    return n;
}

// Checks window @p top as it shows now, named @p where in the failures. Returns one line per failure, keyed as in keyGaps.
static QStringList checkKeys(QWidget *top, const QString &where)
{
    QStringList found;
    QWidget *start = QApplication::focusWidget();

    if (start == nullptr || start->window() != top) {
        found << where + ": opens with no focus in it";
        QTest::keyClick(top, Qt::Key_Tab);
        start = QApplication::focusWidget();
    }

    QMap<const QObject *, QWidget *> stops;

    for (QWidget *w : top->findChildren<QWidget *>()) {
        if (isControl(w, top) && !stops.contains(stopOf(w))) {
            stops[stopOf(w)] = w;
        }
    }

    QSet<const QObject *> reached;

    const int steps = top->findChildren<QWidget *>().size(); // cell widgets take Tab stops too

    for (int i = 0; start != nullptr && i < steps; i++) {
        QWidget *before = QApplication::focusWidget();
        reached << stopOf(controlOf(before));
        QWidget *after = before;

        // Tab first walks the links of a label, so a trap is a control that keeps the focus for many presses.
        for (int press = 0; press < 20 && after == before; press++) {
            QTest::keyClick(before, Qt::Key_Tab);
            after = QApplication::focusWidget();
        }


        if (after == nullptr || after->window() != top) {
            found << a11yKey(controlOf(before)) + ": Tab leaves the window (" + where + ")";
            break;
        }

        if (after == before && tabStops(top) > 1) {
            found << a11yKey(controlOf(before)) + ": Tab stays in it, a keyboard trap (" + where + ")";
            break;
        }

        if (controlOf(after) == controlOf(start)) {
            break;
        }
    }

    for (auto it = stops.cbegin(); it != stops.cend(); ++it) {
        if (!reached.contains(it.key())) {
            found << a11yKey(it.value()) + ": Tab never reaches it (" + where + ")";
        }
    }

    return found;
}

// Shows and activates @p w, then checks it.
static QStringList openAndCheck(QWidget *w, const QString &where)
{
    w->show();
    w->activateWindow();
    expect(waitFor([w] { return QApplication::activeWindow() == w; }), qPrintable(where + " becomes active"));
    return checkKeys(w, where);
}

// Runs a probe dialog built by @p build through the checker, and returns the keys it flags.
static QStringList probe(const std::function<void(QDialog *)> &build)
{
    QDialog d;
    new QHBoxLayout(&d);
    build(&d);
    QStringList keys;

    for (const QString &f : openAndCheck(&d, "probe")) {
        keys << f.section(": ", 0, 0);
    }

    keys.sort();

    d.hide();
    return keys;
}

static QWidget *add(QDialog *d, QWidget *w, const char *name)
{
    w->setObjectName(name);
    d->layout()->addWidget(w);
    return w;
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true); // a run outside ctest must not touch the real settings
    QApplication qapp(argc, argv);
    QGuiApplication::styleHints()->setTabFocusBehavior(Qt::TabFocusAllControls); // as macOS with full keyboard access

    // Each probe must flag exactly its bad controls.
    const QStringList skipped = probe([](QDialog * d) {
        add(d, new QLineEdit, "first");
        add(d, new QPushButton("Skipped"), "skipped")->setFocusPolicy(Qt::ClickFocus);
        add(d, new QPushButton("Last"), "last");
    });
    expect(skipped == QStringList{"QDialog::skipped"}, qPrintable("a button with no Tab focus is flagged: " + skipped.join(", ")));
    const QStringList trapped = probe([](QDialog * d) {
        add(d, new QLineEdit, "first");
        add(d, new QPlainTextEdit, "trap");
        add(d, new QPushButton("Last"), "last");
    });
    expect(trapped == QStringList{"QDialog::last", "QDialog::trap"}, qPrintable("a text box that keeps Tab is flagged: " + trapped.join(", ")));
    const QStringList unfocused = probe([](QDialog * d) {
        add(d, new QPushButton("Mouse"), "mouse")->setFocusPolicy(Qt::NoFocus);
    });
    expect(unfocused == QStringList{"QDialog::mouse", "probe"}, qPrintable("a dialog with no focus is flagged: " + unfocused.join(", ")));
    const QStringList clickables = probe([](QDialog * d) {
        add(d, new QLineEdit, "first");
        add(d, new QLabel("<a href=\"https://www.httrack.com/\">Site</a>"), "link");
        add(d, new QLabel("Banner"), "banner")->setCursor(Qt::PointingHandCursor);
    });
    expect(clickables == QStringList{"QDialog::banner", "QDialog::link"}, qPrintable("a link or a clickable label out of Tab's reach is flagged: " + clickables.join(", ")));
    const QStringList radios = probe([](QDialog * d) {
        add(d, new QRadioButton("One"), "one");
        add(d, new QRadioButton("Two"), "two");
        add(d, new QPushButton("Last"), "last");
    });
    expect(radios.isEmpty(), qPrintable("Tab may skip the other buttons of a radio group: " + radios.join(", ")));

    QTemporaryDir dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->initOptions();
    const QList<QWidget *> windows = a11yWindows(app, dir.path());
    QStringList found;

    for (QWidget *w : windows) {
        const QString name = w->metaObject()->className();

        if (w == app) {
            app->show();

            for (int n = 0; n < HTTraQt::PageCount; n++) {
                A11yProbe::showPage(app, n);
                found << openAndCheck(app, name + " page " + QString::number(n));
            }
        } else if (QListWidget *pages = w->findChild<QListWidget *>("pageList")) {
            for (int n = 0; n < pages->count(); n++) {
                pages->setCurrentRow(n);
                found << openAndCheck(w, name + " page " + QString::number(n));
            }
        } else {
            found << openAndCheck(w, name);
        }

        if (w != app) {
            w->hide();
        }
    }

    QSet<QString> used;

    for (const QString &f : found) {
        const QString key = f.section(": ", 0, 0);

        if (keyGaps.contains(key)) {
            used << key;
        } else {
            expect(false, qPrintable(f));
        }
    }

    for (auto it = keyGaps.cbegin(); it != keyGaps.cend(); ++it) {
        expect(used.contains(it.key()), qPrintable(it.key() + ": is listed in keyGaps, but Tab reaches it now"));
    }

    if (exitCode() == 0) {
        std::printf("a11ykeys: all checks passed (%d gaps left)\n", int(keyGaps.size()));
    }

    return exitCode();
}
