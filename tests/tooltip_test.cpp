// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// Every visible input control needs a tooltip that says more than its label.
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
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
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

static int failures = 0;
static bool quiet = false;

static void fail(const QString &key, const char *why)
{
    if (!quiet) {
        std::printf("FAIL: %s: %s\n", qPrintable(key), why);
    }

    failures++;
}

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
    "TransferDialog::QCheckBox#1",
    "TransferDialog::QComboBox#1",
    "TransferDialog::QPushButton#1",
    "buttonPanel::backButton",
    "buttonPanel::helpButton",
    "buttonPanel::nextButton",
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
    if (qobject_cast<const QScrollBar *>(w) || qobject_cast<const QHeaderView *>(w) || w->objectName().startsWith("qt_")) {
        return false;
    }

    for (const QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) { // the parts of a Qt control
        if (qobject_cast<const QComboBox *>(p) || qobject_cast<const QAbstractSpinBox *>(p)) {
            return false;
        }
    }

    if (const QTextEdit *t = qobject_cast<const QTextEdit *>(w)) {
        return !t->isReadOnly();
    }

    if (const QPlainTextEdit *t = qobject_cast<const QPlainTextEdit *>(w)) {
        return !t->isReadOnly();
    }

    return qobject_cast<const QLineEdit *>(w) || qobject_cast<const QAbstractButton *>(w) || qobject_cast<const QComboBox *>(w)
           || qobject_cast<const QAbstractSpinBox *>(w) || qobject_cast<const QAbstractSlider *>(w)
           || qobject_cast<const QAbstractItemView *>(w);
}

// Returns the page or dialog around @p w: the nearest HTTraQt class, whose name the inventory uses.
static QWidget *ownerOf(QWidget *w)
{
    for (QWidget *p = w->parentWidget(); p != nullptr; p = p->parentWidget()) {
        if (p->metaObject()->className()[0] != 'Q') {
            return p;
        }
    }

    return w->window();
}

static QString plain(const QString &text)
{
    const QString t = Qt::mightBeRichText(text) ? QTextDocumentFragment::fromHtml(text).toPlainText() : text;
    return QString(t).remove('&').remove(':').trimmed().toLower();
}

// Checks every input control in @p top, and records in @p seen the keys it found.
static void checkWindow(QWidget *top, QSet<QString> &seen)
{
    QMap<const QWidget *, QString> buddyText;
    QMap<QString, int> unnamed;

    for (const QLabel *l : top->findChildren<QLabel *>()) {
        if (l->buddy() != nullptr) {
            buddyText[l->buddy()] = l->text();
        }
    }

    for (QWidget *w : top->findChildren<QWidget *>()) {
        QWidget *owner = ownerOf(w);

        if (w->window() != top || !isInput(w) || !w->isVisibleTo(owner)) { // a hidden page still counts
            continue;
        }

        QString key = QString(owner->metaObject()->className()) + "::" + w->objectName();

        if (w->objectName().isEmpty()) { // a control built in C++: its class and rank, in creation order
            key += QString(w->metaObject()->className()) + "#" + QString::number(++unnamed[key + w->metaObject()->className()]);
        }

        const QString tip = plain(w->toolTip());
        const QAbstractButton *b = qobject_cast<const QAbstractButton *>(w);
        const QString label = plain(b != nullptr ? b->text() : buddyText.value(w));
        seen << key;

        if (labelSuffices.contains(key)) {
            continue;
        } else if (tip.isEmpty() && !toolTipGaps.contains(key)) {
            fail(key, "no tooltip");
        } else if (!tip.isEmpty() && toolTipGaps.contains(key)) {
            fail(key, "has a tooltip now, so remove it from toolTipGaps");
        } else if (!tip.isEmpty() && tip == label) {
            fail(key, "the tooltip only repeats the label");
        }
    }
}

int main(int argc, char *argv[])
{
    QApplication qapp(argc, argv);
    QTemporaryDir dir;
    HTTraQt *app = new HTTraQt(0, Qt::Window);
    app->initOptions();

    QList<QWidget *> windows = {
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

    // the checker must catch a missing tooltip and one that repeats a label or a buddy label
    QDialog probe;
    QCheckBox *repeats = new QCheckBox("&Get images:", &probe);
    repeats->setObjectName("repeats");
    repeats->setToolTip("get images");
    QLabel *buddy = new QLabel("&Name:", &probe);
    QLineEdit *edit = new QLineEdit(&probe);
    edit->setObjectName("edit");
    edit->setToolTip("<b>Name</b>");
    buddy->setBuddy(edit);
    (new QPushButton(&probe))->setObjectName("bare");
    QSet<QString> probeSeen;
    quiet = true;
    checkWindow(&probe, probeSeen);
    quiet = false;

    if (failures != 3 || probeSeen.size() != 3) {
        std::printf("FAIL: the checker found %d of 3 bad controls in %d\n", failures, int(probeSeen.size()));
        return 1;
    }

    failures = 0;

    for (QWidget *w : windows) {
        checkWindow(w, seen);
    }

    for (const QString &key : toolTipGaps + labelSuffices) {
        if (!seen.contains(key)) {
            fail(key, "is listed but no visible control has this name");
        }
    }

    if (failures == 0) {
        std::printf("tooltip: all checks passed (%d gaps left)\n", int(toolTipGaps.size()));
    }

    return failures == 0 ? 0 : 1;
}
