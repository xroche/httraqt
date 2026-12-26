// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/browserlogin.h"

#include <QDir>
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

/// Returns the name of the profile of the project in PROJECTDIR, or "" when it gets none.
static QString profileKey(const QString &projectDir)
{
    // Refuse "..", as loginsHeldFor() does: cleanPath folds it lexically, but the kernel resolves it after symlinks.
    if (projectDir.isEmpty() || QDir::fromNativeSeparators(projectDir).split('/').contains("..")) {
        return QString();
    }

    return "login:" + QDir::cleanPath(QDir(projectDir).absolutePath());
}

QWebEngineProfile *findLoginProfile(QObject *owner, const QString &projectDir)
{
    const QString key = profileKey(projectDir);
    return owner == nullptr || key.isEmpty() ? nullptr
           : owner->findChild<QWebEngineProfile *>(key, Qt::FindDirectChildrenOnly);
}

/// Returns the profile OWNER keeps for the project in PROJECTDIR, made on first use, or null when it gets none.
static QWebEngineProfile *projectProfile(const QString &projectDir, QObject *owner)
{
    const QString key = profileKey(projectDir);

    if (key.isEmpty()) {
        return nullptr;
    }

    QWebEngineProfile *p = findLoginProfile(owner, projectDir);

    if (p == nullptr) {
        // A profile without a storage name is off the record.
        p = new QWebEngineProfile(owner);
        p->setObjectName(key);
    }

    // Last among the owner's children, so the owner deletes every login window before the profile.
    p->setParent(nullptr);
    p->setParent(owner);
    return p;
}

QList<QNetworkCookie> loginProfileCookies(QObject *owner, const QString &projectDir)
{
    QWebEngineProfile *p = findLoginProfile(owner, projectDir);
    LoginCookieJar *jar = p == nullptr ? nullptr : p->findChild<LoginCookieJar *>(QString(), Qt::FindDirectChildrenOnly);
    return jar == nullptr ? QList<QNetworkCookie>() : jar->cookies.values();
}

void forgetLoginProfile(QObject *owner, const QString &projectDir)
{
    QWebEngineProfile *p = findLoginProfile(owner, projectDir);

    if (p == nullptr) {
        return;
    }

    // Renamed first, so a window opened while the others close gets a new profile.
    p->setObjectName(QString());

    for (BrowserLoginWindow *w : owner->findChildren<BrowserLoginWindow *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (w->profile == p) {
            w->dropBrowser();
        }
    }

    delete p;
}

LoginCookieJar::LoginCookieJar(QWebEngineProfile *profile) : QObject(profile)
{
    QWebEngineCookieStore *store = profile->cookieStore();
    connect(store, &QWebEngineCookieStore::cookieAdded, this, [this](const QNetworkCookie & c) {
        cookies.insert(cookieKey(c), c);
    });
    connect(store, &QWebEngineCookieStore::cookieRemoved, this, [this](const QNetworkCookie & c) {
        cookies.remove(cookieKey(c));
    });
}

BrowserLoginWindow::BrowserLoginWindow(const QUrl &start, const QString &title, const QString &doneText,
                                       const QString &tlsMessage, const QString &crashMessage, const QString &helpText,
                                       const QUrl &helpPage, const QString &goText, const QString &clearText,
                                       const QString &projectDir, QWidget *parent)
    : QDialog(parent), project(projectDir), tlsMessage(tlsMessage), crashMessage(crashMessage), profile(nullptr),
      ownsProfile(false), page(nullptr), view(nullptr), jar(nullptr)
{
    setWindowTitle(title);
    resize(900, 700);

    address = new QLineEdit(start.toString(), this);
    goButton = new QPushButton(goText, this);
    clearButton = new QPushButton(clearText, this);
    status = new QLabel(this);
    status->setWordWrap(true);
    QPushButton *helpButton = new QPushButton(helpText, this);
    doneButton = new QPushButton(doneText, this);

    // Enter belongs to the address and to the page, so no button may take it.
    const QList<QPushButton *> allButtons = {goButton, clearButton, helpButton, doneButton};

    for (QPushButton *b : allButtons) {
        b->setAutoDefault(false);
    }

    QVBoxLayout *layout = new QVBoxLayout(this);
    QHBoxLayout *bar = new QHBoxLayout();
    bar->addWidget(address, 1);
    bar->addWidget(goButton);
    bar->addWidget(clearButton);
    layout->addLayout(bar);
    layout->addWidget(status);
    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->addWidget(helpButton);
    buttons->addWidget(doneButton, 1);
    layout->addLayout(buttons);

    connect(helpButton, &QPushButton::clicked, this, [this, helpPage]() {
        emit helpRequested(helpPage);
    });

    connect(address, &QLineEdit::returnPressed, this, &BrowserLoginWindow::openAddress);
    connect(goButton, &QPushButton::clicked, this, &BrowserLoginWindow::openAddress);
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        emit cleared(project);

        // The owner closes the window of a running mirror's re-login.
        if (!isVisible()) {
            if (ownsProfile) {
                dropBrowser();
            } else {
                forgetLoginProfile(parentWidget(), project);
            }

            return;
        }

        // As in WinHTTrack, the window stays open on the same page, signed out.
        QUrl url = view->url();

        if (url.isEmpty()) {
            url = QUrl(address->text().trimmed());
        }

        // The page must go before its profile.
        delete view;
        view = nullptr;
        delete page;
        page = nullptr;
        jar = nullptr;

        if (ownsProfile) {
            delete profile;
        }

        // Without a profile, this window is not cancelled with the project's others.
        profile = nullptr;

        if (!ownsProfile) {
            // Cookies alone are not enough, because a site may keep its login in local storage or IndexedDB.
            forgetLoginProfile(parentWidget(), project);
        }

        visited.clear();
        status->clear();
        buildBrowser(url);
    });

    connect(doneButton, &QPushButton::clicked, this, [this]() {
        // Cookies arrive from the browser process on their own, so give the last ones a moment.
        // As in WinHTTrack, nothing may change the profile meanwhile.
        doneButton->setEnabled(false);
        address->setEnabled(false);
        goButton->setEnabled(false);
        clearButton->setEnabled(false);
        QTimer::singleShot(300, this, &QDialog::accept);
    });

    buildBrowser(start);
}

void BrowserLoginWindow::buildBrowser(const QUrl &url)
{
    ownsProfile = false;

    // The app always gives both. A window without them, as in tests, gets a profile of its own.
    if (parentWidget() != nullptr && !project.isEmpty()) {
        profile = projectProfile(project, parentWidget());
    }

    if (profile == nullptr) {
        profile = new QWebEngineProfile(this);
        ownsProfile = true;
    }

    page = new QWebEnginePage(profile, this);
    view = new QWebEngineView(this);
    view->setPage(page);
    // Between the address bar and the status line.
    static_cast<QVBoxLayout *>(layout())->insertWidget(1, view, 1);

    connect(view, &QWebEngineView::urlChanged, this, [this](const QUrl & url) {
        address->setText(url.toString());

        if (visited.isEmpty() || visited.last() != url) {
            visited.append(url);
        }
    });
    connect(page, &QWebEnginePage::certificateError, this, [this](const QWebEngineCertificateError & e) {
        status->setText(tlsMessage + " " + e.url().host() + ": " + e.description());
    });
    connect(page, &QWebEnginePage::renderProcessTerminated, this,
    [this](QWebEnginePage::RenderProcessTerminationStatus s, int) {
        if (s != QWebEnginePage::NormalTerminationStatus) {
            status->setText(crashMessage);
        }
    });

    jar = profile->findChild<LoginCookieJar *>(QString(), Qt::FindDirectChildrenOnly);

    if (jar == nullptr) {
        jar = new LoginCookieJar(profile);
    }

    view->load(url);
}

BrowserLoginWindow::~BrowserLoginWindow()
{
    // The page must go before its profile.
    delete view;
    delete page;

    if (ownsProfile) {
        delete profile;
    }
}

void BrowserLoginWindow::dropBrowser()
{
    delete view;
    view = nullptr;
    delete page;
    page = nullptr;

    if (ownsProfile) {
        delete profile;
    }

    profile = nullptr;
    jar = nullptr;
    goButton->setEnabled(false);
    clearButton->setEnabled(false);
    doneButton->setEnabled(false);
    reject();
}

void BrowserLoginWindow::openAddress()
{
    QString typed = address->text().trimmed();

    if (typed.isEmpty() || view == nullptr) {
        return;
    }

    // A bare host is what most people type. As in WinHTTrack, a port number does not read as a scheme.
    if (!typed.contains(":/")) {
        typed.prepend("http://");
    }

    view->load(QUrl(typed));
}

QList<QUrl> BrowserLoginWindow::hostUrls() const
{
    // A redirect may pass through a host without a page change, but the host still sets cookies.
    QList<QUrl> urls = visited;

    for (const QNetworkCookie &c : cookies()) {
        QUrl u;
        u.setScheme("https");
        u.setHost(c.domain().startsWith('.') ? c.domain().mid(1) : c.domain());
        urls.append(u);
    }

    return urls;
}

QList<QNetworkCookie> BrowserLoginWindow::cookies() const
{
    return jar == nullptr ? QList<QNetworkCookie>() : jar->cookies.values();
}

QUrl BrowserLoginWindow::landedUrl() const
{
    return view == nullptr ? QUrl() : view->url();
}

QString BrowserLoginWindow::userAgent() const
{
    return profile == nullptr ? QString() : profile->httpUserAgent();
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
