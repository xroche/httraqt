// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QTimer>
#include "LinkDialog.h"

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static QList<QRadioButton *> rows(LinkDialog &d)
{
    return d.findChildren<QRadioButton *>();
}

// Runs the dialog, lets @p act click in it, and gives the answer.
template<typename F> static QByteArray run(const QString &question, const QStringList &scopes, F act)
{
    LinkDialog d(question, scopes);
    QTimer::singleShot(0, &d, [&d, act]() {
        act(d);
    });
    d.exec();
    return d.answer();
}

static void ok(LinkDialog &d)
{
    d.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    const char *const fixed[] = { "0", "1", "2", "4", "5", "6" };

    for (int r = LinkDialog::IgnoreLink; r <= LinkDialog::MirrorDomain; r++) {
        expect(LinkDialog::ruleAnswer(r, -1) == fixed[r], "each fixed row gives its engine answer");
    }

    expect(LinkDialog::ruleAnswer(LinkDialog::IgnoreBelow, 2) == "2002", "Ignore below gives 2000 + k");
    expect(LinkDialog::ruleAnswer(LinkDialog::MirrorBelow, 0) == "1000", "Mirror below gives 1000 + k");
    expect(LinkDialog::ruleAnswer(LinkDialog::MirrorBelow, -1) == "", "a scope row with no scope gives nothing");
    expect(LinkDialog::ruleAnswer(-1, 0) == "" && LinkDialog::ruleAnswer(8, 0) == "", "no row gives nothing");

    expect(LinkDialog::hostScopes("download.example.co.uk/x")
           == QStringList({"download.example.co.uk", "example.co.uk", "co.uk"}), "the engine's scopes, narrowest first");
    expect(LinkDialog::hostScopes("127.0.0.1/x").isEmpty(), "an IP address has no scope");

    const QStringList scopes = {"a.b.example.com", "b.example.com", "example.com"};

    expect(run("a.b.example.com/x", scopes, ok) == "0", "OK alone ignores the link");
    expect(run("a.b.example.com/x", scopes, [](LinkDialog &d) {
        rows(d)[LinkDialog::MirrorSite]->click();
        ok(d);
    }) == "5", "a fixed row gives its answer");
    expect(run("a.b.example.com/x", scopes, [](LinkDialog &d) {
        d.findChild<QComboBox *>()->setCurrentIndex(1);
        expect(rows(d)[LinkDialog::IgnoreBelow]->text() == "Ignore b.example.com and every host below it",
               "the scope rows name the chosen host");
        rows(d)[LinkDialog::IgnoreBelow]->click();
        ok(d);
    }) == "2001", "Ignore below takes the chosen scope");
    expect(run("a.b.example.com/x", scopes, [](LinkDialog &d) {
        d.findChild<QComboBox *>()->setCurrentIndex(2);
        rows(d)[LinkDialog::MirrorBelow]->click();
        ok(d);
    }) == "1002", "Mirror below takes the chosen scope");
    expect(run("a.b.example.com/x", scopes, [](LinkDialog &d) {
        for (QPushButton *b : d.findChildren<QPushButton *>()) {
            if (b->text() == "Ignore all") {
                b->click();
            }
        }
    }) == "*", "Ignore all stops the questions");
    expect(run("a.b.example.com/x", scopes, [](LinkDialog &d) {
        rows(d)[LinkDialog::MirrorSite]->click();
        d.reject();
    }) == "", "closing the window ignores the link");

    {
        LinkDialog d("<b>10.0.0.1</b>/x", QStringList());
        expect(rows(d)[LinkDialog::IgnoreBelow]->isHidden() && rows(d)[LinkDialog::MirrorBelow]->isHidden()
               && d.findChild<QComboBox *>()->isHidden(), "no scope hides the scope rows");
        bool plain = false;

        for (QLabel *l : d.findChildren<QLabel *>()) {
            plain = plain || (l->text() == "<b>10.0.0.1</b>/x" && l->textFormat() == Qt::PlainText);
        }

        expect(plain, "the link shows as plain text");
    }

    if (failures == 0) {
        std::printf("linkdialog: all checks passed\n");
    }

    return failures == 0 ? 0 : 1;
}
