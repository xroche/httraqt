// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/browserlogin.h"

#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWebEngineCertificateError>
#include <QWebEngineCookieStore>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>

static QString cookieKey(const QNetworkCookie &c)
{
    return c.domain() + "\t" + c.path() + "\t" + QString::fromUtf8(c.name());
}

BrowserLoginWindow::BrowserLoginWindow(const QUrl &start, const QString &title, const QString &doneText,
                                       const QString &tlsMessage, const QString &crashMessage, const QString &helpText,
                                       const QUrl &helpPage, QWidget *parent)
    : QDialog(parent), profile(nullptr), page(nullptr)
{
    setWindowTitle(title);
    resize(900, 700);

    // A profile without a name is off the record.
    profile = new QWebEngineProfile(this);
    page = new QWebEnginePage(profile, this);
    view = new QWebEngineView(this);
    view->setPage(page);

    address = new QLineEdit(this);
    address->setReadOnly(true);
    status = new QLabel(this);
    status->setWordWrap(true);
    QPushButton *helpButton = new QPushButton(helpText, this);
    doneButton = new QPushButton(doneText, this);
    doneButton->setDefault(true);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(address);
    layout->addWidget(view, 1);
    layout->addWidget(status);
    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->addWidget(helpButton);
    buttons->addWidget(doneButton, 1);
    layout->addLayout(buttons);

    connect(helpButton, &QPushButton::clicked, this, [helpPage]() {
        QDesktopServices::openUrl(helpPage);
    });

    connect(doneButton, &QPushButton::clicked, this, [this]() {
        // Cookies arrive from the browser process on their own, so give the last ones a moment.
        doneButton->setEnabled(false);
        QTimer::singleShot(300, this, &QDialog::accept);
    });
    connect(view, &QWebEngineView::urlChanged, this, [this](const QUrl & url) {
        address->setText(url.toString());

        if (visited.isEmpty() || visited.last() != url) {
            visited.append(url);
        }
    });
    connect(page, &QWebEnginePage::certificateError, this, [this, tlsMessage](const QWebEngineCertificateError & e) {
        status->setText(tlsMessage + " " + e.url().host() + ": " + e.description());
    });
    connect(page, &QWebEnginePage::renderProcessTerminated, this,
    [this, crashMessage](QWebEnginePage::RenderProcessTerminationStatus s, int) {
        if (s != QWebEnginePage::NormalTerminationStatus) {
            status->setText(crashMessage);
        }
    });

    QWebEngineCookieStore *store = profile->cookieStore();
    connect(store, &QWebEngineCookieStore::cookieAdded, this, [this](const QNetworkCookie & c) {
        jar.insert(cookieKey(c), c);
    });
    connect(store, &QWebEngineCookieStore::cookieRemoved, this, [this](const QNetworkCookie & c) {
        jar.remove(cookieKey(c));
    });
    store->loadAllCookies();

    view->load(start);
}

BrowserLoginWindow::~BrowserLoginWindow()
{
    // The page must go before its profile.
    delete view;
    delete page;
    delete profile;
}

QList<QUrl> BrowserLoginWindow::hostUrls() const
{
    // A redirect may pass through a host without a page change, but the host still sets cookies.
    QList<QUrl> urls = visited;

    for (const QNetworkCookie &c : jar) {
        QUrl u;
        u.setScheme("https");
        u.setHost(c.domain().startsWith('.') ? c.domain().mid(1) : c.domain());
        urls.append(u);
    }

    return urls;
}

QUrl BrowserLoginWindow::landedUrl() const
{
    return view->url();
}

QString BrowserLoginWindow::userAgent() const
{
    return profile->httpUserAgent();
}


LoginBundle BrowserLoginWindow::login(const QString &url) const
{
    LoginBundle b;
    b.url = url;
    b.agent = userAgent();
    b.hosts = loginHostList(hostUrls(), loginMaxHosts);
    b.paste = loginCookiesText(cookies());
    return b;
}
