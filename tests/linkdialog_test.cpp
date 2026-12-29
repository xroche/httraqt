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
#include "check.h"
#include "altletter.h"

// The buttons come back in creation order, which is Rule order.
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

    expect(LinkDialog::ruleAnswer(LinkDialog::IgnoreLink, -1) == "0", "Ignore this link gives 0");
    expect(LinkDialog::ruleAnswer(LinkDialog::IgnoreDir, -1) == "1", "Ignore directory gives 1");
    expect(LinkDialog::ruleAnswer(LinkDialog::IgnoreDomain, -1) == "2", "Ignore domain gives 2");
    expect(LinkDialog::ruleAnswer(LinkDialog::PageOnly, -1) == "4", "Catch this page only gives 4");
    expect(LinkDialog::ruleAnswer(LinkDialog::MirrorSite, -1) == "5", "Mirror site gives 5");
    expect(LinkDialog::ruleAnswer(LinkDialog::MirrorDomain, -1) == "6", "Mirror domain gives 6");
    expect(LinkDialog::ruleAnswer(LinkDialog::IgnoreBelow, 2) == "2002", "Ignore below gives 2000 + k");
    expect(LinkDialog::ruleAnswer(LinkDialog::MirrorBelow, 0) == "1000", "Mirror below gives 1000 + k");
    expect(LinkDialog::ruleAnswer(LinkDialog::MirrorBelow, -1) == "", "a scope row with no scope gives nothing");
    expect(LinkDialog::ruleAnswer(-1, 0) == "" && LinkDialog::ruleAnswer(LinkDialog::MirrorBelow + 1, 0) == "", "no row gives nothing");

    expect(LinkDialog::hostScopes("download.example.co.uk/x")
           == QStringList({"download.example.co.uk", "example.co.uk", "co.uk"}), "the engine's scopes, narrowest first");
    expect(LinkDialog::hostScopes("127.0.0.1/x").isEmpty(), "an IP address has no scope");

    const QStringList scopes = {"a.b.example.com", "b.example.com", "example.com"};

    {
        LinkDialog d("a.b.example.com/x", scopes);
        const QStringList labels = {"Ignore this link", "Ignore directory", "Ignore domain",
                                    "Catch this page only", "Mirror site", "Mirror domain"
                                   };

        for (int r = LinkDialog::IgnoreLink; r <= LinkDialog::MirrorDomain; r++) {
            expect(noAlt(rows(d)[r]->text()) == labels[r], "each fixed row is labelled for its answer");
        }

        d.findChild<QComboBox *>()->setCurrentIndex(1);
        int count;

        for (int r : {LinkDialog::IgnoreBelow, LinkDialog::MirrorBelow}) {
            expect(letterAt(rows(d)[r]->text(), count) >= 0 && count == 1, "a scope row named again keeps one Alt letter");
        }
    }

    expect(run("a.b.example.com/x", scopes, ok) == "0", "OK alone ignores the link");
    expect(run("a.b.example.com/x", scopes, [](LinkDialog &d) {
        rows(d)[LinkDialog::MirrorSite]->click();
        ok(d);
    }) == "5", "a fixed row gives its answer");
    expect(run("a.b.example.com/x", scopes, [](LinkDialog &d) {
        d.findChild<QComboBox *>()->setCurrentIndex(1);
        expect(noAlt(rows(d)[LinkDialog::IgnoreBelow]->text()) == "Ignore b.example.com and every host below it",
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
            if (noAlt(b->text()) == "Ignore all") {
                b->click();
            }
        }
    }) == "*", "Ignore all gives *");
    expect(run("a.b.example.com/x", scopes, [](LinkDialog &d) {
        rows(d)[LinkDialog::MirrorSite]->click();
        d.reject();
    }) == "", "closing the window ignores the link");

    {
        LinkDialog d("a&b.example.com/x", {"a&b.example.com", "example.com"});
        expect(noAlt(rows(d)[LinkDialog::MirrorBelow]->text()) == "Mirror a&b.example.com and every host below it",
               "a & in the host is not a mnemonic");
    }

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

    return exitCode();
}
