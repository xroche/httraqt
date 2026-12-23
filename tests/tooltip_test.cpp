// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Every visible input control needs a tooltip that says more than its label.
// To fix a failure, edit one of the two lists below. A key is Owner::objectName,
// or Owner::Class#N for a control built in C++ without a name.
// The tooltip work is done when toolTipGaps is empty.

#include <cstdio>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTextDocumentFragment>
#include <QTextEdit>
#include "httraqt.h"
#include "AboutDialog.h"
#include "AcceptDialog.h"
#include "BuildStringDialog.h"
#include "InsertUrlDialog.h"
#include "LinkDialog.h"
#include "LogDialog.h"
#include "OptionsDialog.h"
#include "TransferDialog.h"

// Controls with no tooltip yet. A tooltip PR removes its controls from here.
static const QSet<QString> toolTipGaps = {
    "AcceptDialog::QPushButton#1",
    "AcceptDialog::QPushButton#2",
    "BuildStringDialog::lineEdit",
    "ConfirmTab::labelHH",
    "ConfirmTab::labelMM",
    "ConfirmTab::labelSS",
    "FinalTab::label4",
    "HTTraQt::dirView",
    "InsertUrlDialog::label1232",
    "InsertUrlDialog::label1233",
    "InsertUrlDialog::label1234",
    "LinkDialog::QComboBox#1",
    "LinkDialog::QPushButton#1",
    "LinkDialog::QPushButton#2",
    "LinkDialog::QRadioButton#1",
    "LinkDialog::QRadioButton#2",
    "LinkDialog::QRadioButton#3",
    "LinkDialog::QRadioButton#4",
    "LinkDialog::QRadioButton#5",
    "LinkDialog::QRadioButton#6",
    "LinkDialog::QRadioButton#7",
    "LinkDialog::QRadioButton#8",
    "LogDialog::QComboBox#1",
    "LogDialog::QLineEdit#1",
    "LogDialog::QPushButton#1",
    "LogDialog::QPushButton#2",
    "LogDialog::QPushButton#3",
    "NewProjTab::comboProjCat",
    "NewProjTab::comboProjName",
    "NewProjTab::editBasePath",
    "NewProjTab::label1228",
    "OptionsDialog::ScrollLeftButton",
    "OptionsDialog::ScrollRightButton",
    "OptionsDialog::pushDefault",
    "OptionsTab::comboAction",
    "OptionsTab::label01",
    "OptionsTab::label04",
    "OptionsTab::label12",
    "OptionsTab::textEdit",
    "ProgressTab::failedSheet",
    "ProgressTab::progressSheet",
    "TransferDialog::QCheckBox#1",
    "TransferDialog::QComboBox#1",
    "TransferDialog::QPushButton#1",
    "buttonPanel::backButton",
    "buttonPanel::helpButton",
    "buttonPanel::nextButton",
    "optionsBrowser::groupBox",
    "optionsBrowser::label1053_1",
    "optionsBrowser::label1053_2",
    "optionsBrowser::label1054",
    "optionsBrowser::lineEdit",
    "optionsBuild::label1030",
    "optionsBuild::label1031",
    "optionsBuild::label1034",
    "optionsBuild::label1035",
    "optionsBuild::label1036",
    "optionsBuild::label1037",
    "optionsBuild::label1038",
    "optionsBuild::label1045",
    "optionsBuild::label1209",
    "optionsExperts::label1021_2",
    "optionsExperts::label1046",
    "optionsExperts::label1047",
    "optionsExperts::label1048",
    "optionsExperts::label1049",
    "optionsFlow::comboMptcp",
    "optionsFlow::label1033",
    "optionsFlow::label1055",
    "optionsFlow::labelConn",
    "optionsFlow::labelRetries",
    "optionsFlow::labelTimeout",
    "optionsLimits::comboMaxConn",
    "optionsLimits::comboMaxLinks",
    "optionsLimits::comboMaxTime",
    "optionsLimits::editMaxHtml",
    "optionsLimits::editMaxNHtml",
    "optionsLimits::editMaxSize",
    "optionsLimits::editPause",
    "optionsLinks::label1021",
    "optionsLinks::label1022",
    "optionsLinks::label1023",
    "optionsLinks::label1024",
    "optionsLog::checkBuildTopIndex",
    "optionsLog::checkLogFiles",
    "optionsLog::checkMakeIndex",
    "optionsLog::checkMakeWordbase",
    "optionsLog::checkNoRecatch",
    "optionsLog::checkStoreAll",
    "optionsLog::comboLogType",
    "optionsMime::ident01",
    "optionsMime::ident02",
    "optionsMime::ident03",
    "optionsMime::ident04",
    "optionsMime::ident05",
    "optionsMime::ident06",
    "optionsMime::ident07",
    "optionsMime::ident08",
    "optionsMime::mime01",
    "optionsMime::mime02",
    "optionsMime::mime03",
    "optionsMime::mime04",
    "optionsMime::mime05",
    "optionsMime::mime06",
    "optionsMime::mime07",
    "optionsMime::mime08",
    "optionsProxy::editLogin",
    "optionsProxy::editPass",
    "optionsProxy::editPort",
    "optionsProxy::editProxy",
    "optionsProxy::labelFtp",
    "optionsRulez::comboBox2008",
    "optionsRulez::label1021_3",
    "optionsRulez::label1022_2",
    "optionsRulez::label1023",
    "optionsRulez::label1023_2",
    "optionsRulez::label1093",
    "optionsRulez::label1094",
    "optionsRulez::lineEdit356",
    "optionsRulez::scanList",
    "optionsSpider::browseCookiesFile",
    "optionsSpider::label1033_2",
    "optionsSpider::label1237",
    "optionsSpider::label1238",
    "optionsSpider::label1239",
    "optionsSpider::label1240",
    "optionsSpider::label1241",
    "optionsSpider::label1242",
    "optionsSpider::label1243",
};

// Controls whose label says everything, so a tooltip would only repeat it.
static const QSet<QString> labelSuffices = {
    "AboutDialog::pushButton",
    "BuildStringDialog::okButton",
    "BuildStringDialog::pushButton",
    "ConfirmTab::radioSave",
    "ConfirmTab::radioStart",
    "FinalTab::label3",
    "InsertUrlDialog::label1",
    "InsertUrlDialog::label2",
    "OptionsDialog::buttonCancel",
    "OptionsDialog::buttonHelp",
    "OptionsDialog::buttonOk",
    "OptionsTab::label05_2",
    "OptionsTab::label1286",
    "buttonPanel::stopButton",
    "optionsBrowser::editFromEmail",
    "optionsBrowser::label1053",
    "optionsExperts::label1029",
    "optionsFlow::checkNoCompression",
    "optionsFlow::comboIPVersion",
    "optionsFlow::editBind",
    "optionsFlow::label1031_2",
    "optionsFlow::label1032",
    "optionsLimits::comboMaxDep",
    "optionsLimits::comboMaxExtDep",
    "optionsLimits::comboMaxTransf",
    "optionsLinks::checkUtf8Links",
    "optionsProxy::labelHide",
};

// Is @p w something the user types in, picks or presses?
static bool isInput(const QWidget *w)
{
    if (qobject_cast<const QScrollBar *>(w) || qobject_cast<const QHeaderView *>(w) || w->objectName().startsWith("qt_")
            || qobject_cast<const QAbstractItemView *>(w->parentWidget())) { // a view's corner button; cell widgets sit in its viewport
        return false;
    }

    for (const QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) {
        if (qobject_cast<const QComboBox *>(p) || qobject_cast<const QAbstractSpinBox *>(p)) {
            return false; // a part of a combo box or spin box, not a control of its own
        }
    }

    if (const QTextEdit *t = qobject_cast<const QTextEdit *>(w)) {
        return !t->isReadOnly();
    }

    if (const QPlainTextEdit *t = qobject_cast<const QPlainTextEdit *>(w)) {
        return !t->isReadOnly();
    }

    if (const QGroupBox *g = qobject_cast<const QGroupBox *>(w)) {
        return g->isCheckable();
    }

    return qobject_cast<const QLineEdit *>(w) || qobject_cast<const QAbstractButton *>(w) || qobject_cast<const QComboBox *>(w)
           || qobject_cast<const QAbstractSpinBox *>(w) || qobject_cast<const QAbstractSlider *>(w)
           || qobject_cast<const QAbstractItemView *>(w);
}

// Returns the page or dialog around @p w, the nearest HTTraQt class, whose name starts each list key.
static QWidget *ownerOf(QWidget *w)
{
    for (QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) {
        if (p->metaObject()->className()[0] != 'Q') {
            return p;
        }
    }

    return w->window();
}

// Would @p w show when its owner shows? A page of a stack or a tab counts as shown.
static bool shownIn(const QWidget *w, const QWidget *owner)
{
    for (const QWidget *p = w; p != owner; p = p->parentWidget()) {
        if (p->isHidden() && !qobject_cast<const QStackedWidget *>(p->parentWidget())) {
            return false;
        }
    }

    return true;
}

// Reduces a label or tooltip to lower-case plain text without '&' and ':', so the two compare.
static QString plain(const QString &text)
{
    const QString t = Qt::mightBeRichText(text) ? QTextDocumentFragment::fromHtml(text).toPlainText() : text;
    return QString(t).remove('&').remove(':').trimmed().toLower();
}

// Returns the visible text of @p w as a button or a group box, or "".
static QString ownText(const QWidget *w)
{
    if (const QAbstractButton *b = qobject_cast<const QAbstractButton *>(w)) {
        return b->text();
    }

    if (const QGroupBox *g = qobject_cast<const QGroupBox *>(w)) {
        return g->title();
    }

    return QString();
}

// Returns the layout under @p layout that holds @p w directly, or nullptr.
static QLayout *layoutHolding(QLayout *layout, const QWidget *w)
{
    for (int i = 0; layout != nullptr && i < layout->count(); i++) {
        if (layout->itemAt(i)->widget() == w) {
            return layout;
        }

        if (QLayout *inner = layoutHolding(layout->itemAt(i)->layout(), w)) {
            return inner;
        }
    }

    return nullptr;
}

// Returns the text of the label that names @p w: its buddy, its form label, or the label just before it.
static QString labelOf(const QWidget *w)
{
    for (const QLabel *l : w->window()->findChildren<QLabel *>()) {
        if (l->buddy() == w) {
            return l->text();
        }
    }

    QLayout *layout = w->parentWidget() != nullptr ? layoutHolding(w->parentWidget()->layout(), w) : nullptr;
    const QWidget *before = nullptr;

    if (QFormLayout *form = qobject_cast<QFormLayout *>(layout)) {
        before = form->labelForField(const_cast<QWidget *>(w));
    } else if (QGridLayout *grid = qobject_cast<QGridLayout *>(layout)) {
        int row, column, rows, columns;
        grid->getItemPosition(grid->indexOf(w), &row, &column, &rows, &columns);
        QLayoutItem *item = column > 0 ? grid->itemAtPosition(row, column - 1) : nullptr;
        before = item != nullptr ? item->widget() : nullptr;
    } else if (layout != nullptr && layout->indexOf(w) > 0) {
        before = layout->itemAt(layout->indexOf(w) - 1)->widget();
    }

    const QLabel *label = qobject_cast<const QLabel *>(before);
    return label != nullptr ? label->text() : QString();
}

// Checks every input control of window @p top, adds the keys it finds to @p seen, and returns one line per failure.
static QStringList checkWindow(QWidget *top, QSet<QString> &seen)
{
    QStringList failures;
    QMap<QString, int> unnamed;

    for (QWidget *w : top->findChildren<QWidget *>()) {
        QWidget *owner = ownerOf(w);

        if (w->window() != top || !isInput(w) || !shownIn(w, owner)) {
            continue;
        }

        QString key = QString(owner->metaObject()->className()) + "::" + w->objectName();

        if (w->objectName().isEmpty()) { // so the key uses the class and the creation rank
            key += QString(w->metaObject()->className()) + "#" + QString::number(++unnamed[key + w->metaObject()->className()]);
        }

        const QString tip = plain(w->toolTip());
        seen << key;

        if (labelSuffices.contains(key) && !tip.isEmpty()) {
            failures << key + ": has a tooltip, so remove it from labelSuffices";
        } else if (labelSuffices.contains(key)) {
            continue;
        } else if (tip.isEmpty() && !toolTipGaps.contains(key)) {
            failures << key + ": no tooltip, so add one, or list the control in labelSuffices";
        } else if (!tip.isEmpty() && toolTipGaps.contains(key)) {
            failures << key + ": has a tooltip now, so remove it from toolTipGaps";
        } else if (!tip.isEmpty() && (tip == plain(ownText(w)) || tip == plain(labelOf(w)))) {
            failures << key + ": the tooltip only repeats a label, so rewrite it, or list the control in labelSuffices";
        }
    }

    return failures;
}

int main(int argc, char *argv[])
{
    QApplication qapp(argc, argv);
    QTemporaryDir dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->initOptions();

    // The checker itself must flag a bare button, and tooltips repeating the control's text or the label before it.
    QDialog probe;
    QHBoxLayout *row = new QHBoxLayout(&probe);
    QCheckBox *repeats = new QCheckBox("&Get images:");
    repeats->setObjectName("repeats");
    repeats->setToolTip("get images");
    QLineEdit *edit = new QLineEdit;
    edit->setObjectName("edit");
    edit->setToolTip("<b>Name</b>");
    QPushButton *bare = new QPushButton;
    bare->setObjectName("bare");
    row->addWidget(repeats);
    row->addWidget(new QLabel("&Name:"));
    row->addWidget(edit);
    row->addWidget(bare);
    QSet<QString> probeSeen;
    const QStringList probeFailures = checkWindow(&probe, probeSeen);

    if (probeFailures.size() != 3 || probeSeen.size() != 3) {
        std::printf("FAIL: self-test: the checker flagged %d of 3 bad controls and saw %d of 3\n",
                    int(probeFailures.size()), int(probeSeen.size()));
        return 1;
    }

    const QList<QWidget *> windows = {
        app,
        new OptionsDialog(app),
        new AcceptDialog(app, {}),
        new BuildStringDialog(app),
        new AboutDialog(app),
        new InsertUrlDialog(app),
        new LinkDialog("question", {"www.example.com"}, app),
        new LogDialog(dir.path(), false, app),
        new TransferDialog([]() { return QVector<t_StatsBuffer>(); }, QString(), app),
    };
    QSet<QString> seen;
    QStringList failures;

    for (QWidget *w : windows) {
        failures << checkWindow(w, seen);
    }

    for (const QString &key : toolTipGaps + labelSuffices) {
        if (!seen.contains(key)) {
            failures << key + ": is listed in toolTipGaps or labelSuffices, but no visible control has this key";
        }
    }

    for (const QString &f : failures) {
        std::printf("FAIL: %s\n", qPrintable(f));
    }

    if (failures.isEmpty()) {
        std::printf("tooltip: all checks passed (%d gaps left)\n", int(toolTipGaps.size()));
    }

    return failures.isEmpty() ? 0 : 1;
}
