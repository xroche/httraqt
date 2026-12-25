// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/browserlogin.h"

#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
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

QString loginProfileDir(const QString &dataDir, const QString &projectDir)
{
    const QByteArray key = QDir::cleanPath(QDir(projectDir).absolutePath()).toUtf8();
    return dataDir + "/browser-profiles/"
           + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex().left(32));
}

/// Returns the profile OWNER keeps for the project in PROJECTDIR, made on first use, or null without a place to keep it.
static QWebEngineProfile *projectProfile(const QString &projectDir, QObject *owner)
{
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    if (dataDir.isEmpty()) {
        return nullptr;
    }

    // Never in the project folder, because that folder is what the user publishes.
    const QString dir = loginProfileDir(dataDir, projectDir);
    QWebEngineProfile *p = owner->findChild<QWebEngineProfile *>(dir, Qt::FindDirectChildrenOnly);

    if (p == nullptr) {
        p = new QWebEngineProfile(QFileInfo(dir).fileName(), owner);
        p->setObjectName(dir);
        p->setPersistentStoragePath(dir);
        p->setCachePath(dir + "/cache");
        p->setHttpCacheType(QWebEngineProfile::MemoryHttpCache);
    }

    // Last among the owner's children, so the owner deletes every login window before the profile.
    p->setParent(nullptr);
    p->setParent(owner);
    return p;
}

/// Holds the cookies of one profile for every window that shares it, because the store reports each cookie once.
class LoginCookieJar : public QObject
{
    public:
        static constexpr const char *name = "httraqt-login-jar";

        explicit LoginCookieJar(QWebEngineProfile *profile) : QObject(profile) {
            setObjectName(name);
            QWebEngineCookieStore *store = profile->cookieStore();
            connect(store, &QWebEngineCookieStore::cookieAdded, this, [this](const QNetworkCookie & c) {
                cookies.insert(cookieKey(c), c);
            });
            connect(store, &QWebEngineCookieStore::cookieRemoved, this, [this](const QNetworkCookie & c) {
                cookies.remove(cookieKey(c));
            });
            store->loadAllCookies();
        }

        QMap<QString, QNetworkCookie> cookies;
};

BrowserLoginWindow::BrowserLoginWindow(const QUrl &start, const QString &title, const QString &doneText,
                                       const QString &tlsMessage, const QString &crashMessage, const QString &helpText,
                                       const QUrl &helpPage, const QString &goText, const QString &clearText,
                                       const QString &projectDir, QWidget *parent)
    : QDialog(parent), profile(nullptr), ownsProfile(false), page(nullptr), jar(nullptr)
{
    setWindowTitle(title);
    resize(900, 700);

    if (parent != nullptr && !projectDir.isEmpty()) {
        profile = projectProfile(projectDir, parent);
    }

    if (profile == nullptr) {
        // A profile without a name is off the record.
        profile = new QWebEngineProfile(this);
        ownsProfile = true;
    }

    page = new QWebEnginePage(profile, this);
    view = new QWebEngineView(this);
    view->setPage(page);

    address = new QLineEdit(start.toString(), this);
    QPushButton *goButton = new QPushButton(goText, this);
    QPushButton *clearButton = new QPushButton(clearText, this);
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
    layout->addWidget(view, 1);
    layout->addWidget(status);
    QHBoxLayout *buttons = new QHBoxLayout();
    buttons->addWidget(helpButton);
    buttons->addWidget(doneButton, 1);
    layout->addLayout(buttons);

    connect(helpButton, &QPushButton::clicked, this, [helpPage]() {
        QDesktopServices::openUrl(helpPage);
    });

    connect(address, &QLineEdit::returnPressed, this, &BrowserLoginWindow::openAddress);
    connect(goButton, &QPushButton::clicked, this, &BrowserLoginWindow::openAddress);
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        profile->cookieStore()->deleteAllCookies();
        view->reload();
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

    // The jar has no meta-object, so it is found by its name.
    jar = static_cast<LoginCookieJar *>(profile->findChild<QObject *>(LoginCookieJar::name, Qt::FindDirectChildrenOnly));

    if (jar == nullptr) {
        jar = new LoginCookieJar(profile);
    }

    view->load(start);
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

void BrowserLoginWindow::openAddress()
{
    QString typed = address->text().trimmed();

    if (typed.isEmpty()) {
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

    for (const QNetworkCookie &c : jar->cookies) {
        QUrl u;
        u.setScheme("https");
        u.setHost(c.domain().startsWith('.') ? c.domain().mid(1) : c.domain());
        urls.append(u);
    }

    return urls;
}

QList<QNetworkCookie> BrowserLoginWindow::cookies() const
{
    return jar->cookies.values();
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
