// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/browserlogin.h"

#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QLockFile>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <QWebEngineCertificateError>
#include <QWebEngineCookieStore>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineView>

static QString profilesRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/login-profiles";
}

void sweepLoginProfiles()
{
    const QDir root(profilesRoot());

    for (const QString &name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString dir = root.filePath(name);
        QLockFile lock(dir + "/owner.lock");
        lock.setStaleLockTime(0);

        // A live window holds the lock, so only an orphan can be taken.
        if (lock.tryLock(0)) {
            lock.unlock();
            QDir(dir).removeRecursively();
        }
    }
}

static QString cookieKey(const QNetworkCookie &c)
{
    return c.domain() + "\t" + c.path() + "\t" + QString::fromUtf8(c.name());
}

BrowserLoginWindow::BrowserLoginWindow(const QUrl &start, const QString &title, const QString &doneText, QWidget *parent)
    : QDialog(parent), profile(nullptr), page(nullptr), browserDied(false)
{
    setWindowTitle(title);
    resize(900, 700);

    profileDir = profilesRoot() + "/" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    QDir().mkpath(profileDir);
    // The lock file stays held until this object is gone, so the sweep leaves a live profile alone.
    lockFile = new QLockFile(profileDir + "/owner.lock");
    lockFile->setStaleLockTime(0);
    lockFile->tryLock(0);

    profile = new QWebEngineProfile(QUuid::createUuid().toString(QUuid::WithoutBraces), this);
    profile->setPersistentStoragePath(profileDir + "/data");
    profile->setCachePath(profileDir + "/cache");
    profile->setPersistentCookiesPolicy(QWebEngineProfile::NoPersistentCookies);
    page = new QWebEnginePage(profile, this);
    view = new QWebEngineView(this);
    view->setPage(page);

    address = new QLineEdit(this);
    address->setReadOnly(true);
    status = new QLabel(this);
    status->setWordWrap(true);
    done = new QPushButton(doneText, this);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(address);
    layout->addWidget(view, 1);
    layout->addWidget(status);
    layout->addWidget(done);

    connect(done, &QPushButton::clicked, this, &BrowserLoginWindow::finishSoon);
    connect(view, &QWebEngineView::urlChanged, this, &BrowserLoginWindow::onUrlChanged);
    connect(page, &QWebEnginePage::certificateError, this, [this](const QWebEngineCertificateError & e) {
        onCertificateError(e.url().host() + ": " + e.description());
    });
    connect(page, &QWebEnginePage::renderProcessTerminated, this, [this](QWebEnginePage::RenderProcessTerminationStatus s, int) {
        if (s != QWebEnginePage::NormalTerminationStatus) {
            onCrashed();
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
    // The page must go before its profile, and the profile before its folder.
    delete view;
    delete page;
    delete profile;
    delete lockFile;
    QDir(profileDir).removeRecursively();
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

void BrowserLoginWindow::onUrlChanged(const QUrl &url)
{
    address->setText(url.toString());

    if (visited.isEmpty() || visited.last() != url) {
        visited.append(url);
    }
}

void BrowserLoginWindow::onCertificateError(const QString &text)
{
    // The page is refused, so the user sees why it stays blank.
    status->setText(tlsMessage + " " + text);
}

void BrowserLoginWindow::onCrashed()
{
    browserDied = true;
    status->setText(crashMessage);
}

void BrowserLoginWindow::finishSoon()
{
    // Cookies arrive from the browser process on their own, so give the last ones a moment.
    done->setEnabled(false);
    QTimer::singleShot(300, this, &QDialog::accept);
}
