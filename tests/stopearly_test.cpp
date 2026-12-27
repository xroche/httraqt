// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

// A Stop pressed in the same event that starts the mirror, so before the engine thread runs, still stops it.

#include "wizardtest.h"

using namespace wizard;

namespace
{
enum OwnStep { WaitEnd = MirrorStarted, Done };

int requests = 0;
bool stopped = false;

// Each page links to the next one, so only a Stop ends the mirror.
QByteArray serve(const QByteArray &)
{
    requests++;
    return "<html><a href=\"p" + QByteArray::number(requests) + ".html\">next</a></html>";
}

void setup(Page page)
{
    if (page != Confirm) {
        return;
    }

    // Connected after the panel's own slot, so it runs right after launch() returns.
    auto *once = new QMetaObject::Connection;
    *once = QObject::connect(app->buttonsWidget->nextButton, &QAbstractButton::clicked, app->buttonsWidget->nextButton, [once] {
        QObject::disconnect(*once);
        delete once;
        stopped = app->mth != nullptr;
        app->onStopAll();
    });
}

void tick(const QString &url, const QString &base)
{
    fillWizard(url, base, "stopearly", setup);

    if (step == WaitEnd && app->currentTab == Final) {
        next();
        qApp->exit();
    }
}

int finish(const QString &)
{
    // A lost Stop follows the links, so the server sees more than the first page.
    if (!stopped || requests > 1) {
        std::printf("FAIL: Stop pressed at the start: %d, %d requests\n", stopped, requests);
        return 1;
    }

    return 0;
}
}

int main(int argc, char **argv)
{
    run(argc, argv, "stopearly", serve, tick, finish);
}
