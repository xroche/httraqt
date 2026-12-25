// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include "includes/browserlogin.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSaveFile>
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

static QString dataLocation()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

/// Returns the file whose presence says that DIR must go before any reuse.
static QString forgetMark(const QString &dir)
{
    return dir + ".forget";
}

/// Returns the file that names the project folder DIR belongs to.
static QString projectNote(const QString &dir)
{
    return dir + ".project";
}

static bool writeFile(const QString &path, const QByteArray &data)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(data) == data.size() && f.flush();
}

QString loginProfileRoot(const QString &dataDir)
{
    return dataDir + "/browser-profiles";
}

QString loginProfileDir(const QString &dataDir, const QString &projectDir)
{
    // Refuse "..", as loginsHeldFor() does: cleanPath folds it lexically, but the kernel resolves it after symlinks.
    if (dataDir.isEmpty() || projectDir.isEmpty() || QDir::fromNativeSeparators(projectDir).split('/').contains("..")) {
        return QString();
    }

    const QByteArray key = QDir::cleanPath(QDir(projectDir).absolutePath()).toUtf8();
    return loginProfileRoot(dataDir) + "/"
           + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex().left(32));
}

/// Returns the profile OWNER keeps for the project in PROJECTDIR, made on first use,
/// or null when it has no place on disk, so that the login stays off the record.
static QWebEngineProfile *projectProfile(const QString &projectDir, QObject *owner)
{
    // Never in the project folder, because that folder is what the user publishes.
    const QString dir = loginProfileDir(dataLocation(), projectDir);

    if (dir.isEmpty()) {
        return nullptr;
    }

    QWebEngineProfile *p = owner->findChild<QWebEngineProfile *>(dir, Qt::FindDirectChildrenOnly);

    if (p == nullptr) {
        // A folder still on its way out is never reused.
        if (QFileInfo::exists(forgetMark(dir)) || !QDir().mkpath(loginProfileRoot(dataLocation()))
                || !writeFile(projectNote(dir), QDir::cleanPath(QDir(projectDir).absolutePath()).toUtf8())) {
            return nullptr;
        }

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

/// Deletes DIR and its notes once the browser has let go of its files, trying again TRIES times.
static void removeProfileDir(const QString &dir, int tries, const std::function<void(bool)> &done)
{
    // The browser closes its files after the profile object is gone, so never in the same event.
    QTimer::singleShot(200, qApp, [dir, tries, done]() {
        const bool removed = QDir(dir).removeRecursively();

        if (removed && !QFileInfo::exists(dir)) {
            QFile::remove(projectNote(dir));
            QFile::remove(forgetMark(dir));

            if (done) {
                done(true);
            }
        } else if (tries > 1) {
            removeProfileDir(dir, tries - 1, done);
        } else if (done) {
            done(false);
        }
    });
}

void forgetLoginProfile(QObject *owner, const QString &projectDir, const std::function<void(bool)> &done)
{
    const QString dir = loginProfileDir(dataLocation(), projectDir);

    if (dir.isEmpty()) {
        if (done) {
            done(true);
        }

        return;
    }

    // Marked first, so a folder that outlives this run is swept at the next start.
    writeFile(forgetMark(dir), QByteArray());
    QWebEngineProfile *p = owner == nullptr ? nullptr : owner->findChild<QWebEngineProfile *>(dir, Qt::FindDirectChildrenOnly);

    if (p != nullptr) {
        for (BrowserLoginWindow *w : owner->findChildren<BrowserLoginWindow *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (w->profile == p) {
                w->dropBrowser();
            }
        }

        delete p;
    }

    removeProfileDir(dir, 50, done);
}

void sweepLoginProfiles()
{
    const QString dataDir = dataLocation();

    if (dataDir.isEmpty()) {
        return;
    }

    const QDir root(loginProfileRoot(dataDir));
    const QDateTime dayAgo = QDateTime::currentDateTimeUtc().addDays(-1);

    for (const QFileInfo &d : root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden)) {
        const QString dir = root.filePath(d.fileName());
        bool drop = QFileInfo::exists(forgetMark(dir));

        if (!drop) {
            // A project that was renamed, moved or deleted by hand leaves its profile behind.
            QFile note(projectNote(dir));
            const QString owner = note.open(QIODevice::ReadOnly) ? QString::fromUtf8(note.readAll()) : QString();
            drop = (owner.isEmpty() || !QFileInfo(owner).isDir()) && d.lastModified() < dayAgo;
        }

        if (drop && QDir(dir).removeRecursively() && !QFileInfo::exists(dir)) {
            QFile::remove(projectNote(dir));
            QFile::remove(forgetMark(dir));
        }
    }

    // Notes left by a folder that is already gone.
    for (const QFileInfo &f : root.entryInfoList(QStringList() << "*.forget" << "*.project", QDir::Files | QDir::Hidden)) {
        if (!QFileInfo::exists(root.filePath(f.completeBaseName()))) {
            QFile::remove(f.absoluteFilePath());
        }
    }
}

LoginCookieJar::LoginCookieJar(QWebEngineProfile *profile, const QString &file) : QObject(profile), file(file)
{
    QFile saved(file);

    if (!file.isEmpty() && saved.open(QIODevice::ReadOnly)) {
        const QDateTime now = QDateTime::currentDateTimeUtc();

        for (const QNetworkCookie &c : QNetworkCookie::parseCookies(saved.readAll())) {
            if (!c.isSessionCookie() && c.expirationDate() > now) {
                cookies.insert(cookieKey(c), c);
            }
        }
    }

    QWebEngineCookieStore *store = profile->cookieStore();
    connect(store, &QWebEngineCookieStore::cookieAdded, this, [this](const QNetworkCookie & c) {
        cookies.insert(cookieKey(c), c);
        save();
    });
    connect(store, &QWebEngineCookieStore::cookieRemoved, this, [this](const QNetworkCookie & c) {
        cookies.remove(cookieKey(c));
        save();
    });
    store->loadAllCookies();
}

void LoginCookieJar::save() const
{
    if (file.isEmpty()) {
        return;
    }

    // The browser keeps only the lasting cookies across runs, so the copy does too.
    QByteArray text;

    for (const QNetworkCookie &c : cookies) {
        if (!c.isSessionCookie()) {
            text += c.toRawForm(QNetworkCookie::Full) + "\n";
        }
    }

    QSaveFile f(file);

    if (f.open(QIODevice::WriteOnly)) {
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        f.write(text);
        f.commit();
    }
}

BrowserLoginWindow::BrowserLoginWindow(const QUrl &start, const QString &title, const QString &doneText,
                                       const QString &tlsMessage, const QString &crashMessage, const QString &helpText,
                                       const QUrl &helpPage, const QString &goText, const QString &clearText,
                                       const QString &projectDir, QWidget *parent)
    : QDialog(parent), project(projectDir), profile(nullptr), ownsProfile(false), page(nullptr), jar(nullptr)
{
    setWindowTitle(title);
    resize(900, 700);

    // The app always gives both. A window without them, as in tests, browses off the record.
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
        emit cleared(project);

        if (ownsProfile) {
            dropBrowser();
        } else {
            // Cookies alone are not enough, because a site may keep its login in local storage or IndexedDB.
            forgetLoginProfile(parentWidget(), project);
        }
    });

    connect(doneButton, &QPushButton::clicked, this, [this]() {
        // Cookies arrive from the browser process on their own, so give the last ones a moment.
        // As in WinHTTrack, nothing may change the profile meanwhile.
        doneButton->setEnabled(false);
        goButton->setEnabled(false);
        clearButton->setEnabled(false);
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

    jar = profile->findChild<LoginCookieJar *>(QString(), Qt::FindDirectChildrenOnly);

    if (jar == nullptr) {
        jar = new LoginCookieJar(profile, ownsProfile ? QString() : profile->persistentStoragePath() + "/httraqt-cookies.txt");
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
