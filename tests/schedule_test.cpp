// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// The start time fields act as in WinHTTrack: two digits each, -#u only when HH is set, values clamped,
// kept by Back then Next, and cleared by Cancel.

#include "wizardtest.h"
#include "ConfirmTab.h"

using namespace wizard;

namespace
{
enum OwnStep { BackToOptions = MirrorStarted, NextAgain, CheckKept, CheckCleared, Done };

ConfirmTab *confirm()
{
    return static_cast<ConfirmTab *>(app->widgets[Confirm]);
}

QString argumentFor(const char *hh, const char *mm, const char *ss)
{
    confirm()->labelHH->setText(hh);
    confirm()->labelMM->setText(mm);
    confirm()->labelSS->setText(ss);
    return confirm()->scheduleArgument();
}

bool accepts(QLineEdit *field, QString text)
{
    int pos = 0;
    return text.size() <= field->maxLength() && field->validator() != nullptr && field->validator()->validate(text, pos) != QValidator::Invalid;
}

void checkFields()
{
    for (QLineEdit *field : {confirm()->labelHH, confirm()->labelMM, confirm()->labelSS}) {
        if (!accepts(field, "07") || accepts(field, "123") || accepts(field, "1a") || accepts(field, "-1")) {
            fail("a time field does not take two digits only");
        }
    }

    if (confirm()->labelHH->accessibleName() != cTranslator::translate(_HOURS) || confirm()->labelMM->accessibleName() != cTranslator::translate(_MINUTES)
            || confirm()->labelSS->accessibleName() != cTranslator::translate(_SECONDS)) {
        fail("the time fields are not named Hours, Minutes and Seconds");
    }

    if (!argumentFor("", "30", "15").isEmpty()) {
        fail("MM and SS without HH start a wait");
    }

    if (argumentFor("25", "", "") != "-#u82800") {
        fail("HH 25 is not clamped to 23");
    }

    if (argumentFor("1", "75", "99") != "-#u7199") {
        fail("MM and SS 75 and 99 are not clamped to 59");
    }

    if (argumentFor("8", "5", "") != "-#u29100") {
        fail("08:05 is not sent as 29100 seconds");
    }
}

void tick(const QString &url, const QString &base)
{
    if (step < MirrorStarted) {
        if (step == ConfirmStart && app->currentTab == Confirm) {
            checkFields();
            argumentFor("8", "15", "30");
            QTimer::singleShot(0, app->buttonsWidget->backButton, &QAbstractButton::click);
            step = MirrorStarted;
            sinceStep.restart();
        } else {
            fillWizard(url, base, "schedule", [](Page) {});
        }

        return;
    }

    if (sinceStep.elapsed() > 30000) {
        fail("timed out");
    }

    switch (step) {
    case BackToOptions:
        if (app->currentTab == Options) {
            clickNext();
        }

        break;

    case NextAgain:
        if (app->currentTab == Confirm) {
            next();
        }

        break;

    case CheckKept:
        if (confirm()->scheduleArgument() != "-#u29730") {
            fail("Back then Next lost the start time");
        }

        cancelAndDiscard();
        next();
        break;

    case CheckCleared:
        if (app->currentTab == Start) {
            if (!discardAsked) {
                fail("Cancel with typed URLs did not ask to discard them");
            }

            if (!confirm()->labelHH->text().isEmpty() || !confirm()->labelMM->text().isEmpty()
                    || !confirm()->labelSS->text().isEmpty()) {
                fail("Cancel kept the start time");
            }

            next();
            qApp->exit();
        }

        break;

    default:
        break;
    }
}

QByteArray serve(const QByteArray &)
{
    fail("the mirror started");
}

int finish(const QString &)
{
    return step == Done ? 0 : 1;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "schedule", serve, tick, finish);
}
