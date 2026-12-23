// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include "cookiesjar.h"

#ifndef Q_OS_WIN
static bool isPrivate(const QString &path)
{
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                                            | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;
    return QFileInfo::exists(path) && (QFileInfo(path).permissions() & others) == 0;
}
#endif

static int failures = 0;

static void expect(bool ok, const char *what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        failures++;
    }
}

static void write(const QString &path, const QByteArray &data)
{
    QFile f(path);
    expect(f.open(QIODevice::WriteOnly) && f.write(data) == data.size(), "write a fixture");
}

static QByteArray read(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<missing>");
}

// Returns BASE followed by folders, mostly of FILL, so that the path is BYTES long in UTF-8.
static QString pathOfBytes(const QString &base, int bytes, QChar fill)
{
    QString p = base;

    while (bytes - p.toUtf8().size() > 202) {
        p += "/" + QString(100, fill);
    }

    return p + "/" + QString(bytes - p.toUtf8().size() - 1, 'a');
}

int main()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "a temporary folder");
    const QString project = tmp.filePath("my proj");
    const QString jar = project + "/hts-cache/cookies.txt";
    const QString chosen = tmp.filePath("mine.txt");

    expect(copyCookiesIntoProject(" \t", project) == QString() && !QDir(project).exists(), "a blank field copies nothing");

    write(chosen, "one\n");
    expect(copyCookiesIntoProject(" " + chosen + " ", project) == jar && read(jar) == "one\n", "the first copy makes hts-cache");
#ifndef Q_OS_WIN
    expect(QFile::setPermissions(chosen, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadOther)
           && copyCookiesIntoProject(chosen, project) == jar && isPrivate(jar), "the copy is private");
    expect(QFile::setPermissions(jar, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadOther)
           && copyCookiesIntoProject(jar, project) == jar && isPrivate(jar), "a reused jar becomes private");
#endif
    write(chosen, "two\n");
    expect(copyCookiesIntoProject(chosen, project) == jar && read(jar) == "two\n", "each mirror copies afresh");
    expect(read(chosen) == "two\n", "the chosen file is left alone");

    expect(copyCookiesIntoProject(project + "/./hts-cache/cookies.txt", project) == jar && read(jar) == "two\n",
           "choosing the copy itself keeps it");

    QFile::remove(jar);
    expect(QFile::link(chosen, jar) && !copyCookiesIntoProject(chosen, project) && QFileInfo(jar).isSymLink()
           && read(chosen) == "two\n", "a cookies.txt link is refused");
    QFile::remove(jar);
    expect(copyCookiesIntoProject(chosen, project) == jar, "a plain jar again");

#ifndef Q_OS_WIN
    // A linked hts-cache folder is followed, as the engine does.
    const QString linked = tmp.filePath("linked");
    const QString moved = tmp.filePath("moved");
    expect(QDir().mkpath(linked) && QDir().mkpath(moved) && QFile::link(moved, linked + "/hts-cache"), "hts-cache link");
    expect(copyCookiesIntoProject(chosen, linked) == linked + "/hts-cache/cookies.txt" && read(moved + "/cookies.txt") == "two\n"
           && isPrivate(moved + "/cookies.txt"), "a linked cache folder gets a private copy");
#endif

    expect(!copyCookiesIntoProject(tmp.filePath("absent.txt"), project), "a missing file fails");
    expect(!copyCookiesIntoProject(tmp.path(), project), "a folder fails");
    expect(read(jar) == "two\n", "a failed choice keeps the old copy");
    expect(!copyCookiesIntoProject(chosen, QString()), "no project fails");
    write(tmp.filePath("file"), "x");
    expect(!copyCookiesIntoProject(chosen, tmp.filePath("file")), "a project that is a file fails");

    // "/hts-cache/cookies.txt" adds 22 bytes.
    // The copy itself, because Qt copies through a longer temporary name that macOS refuses near 1023 bytes.
    const QString base = QDir(tmp.path()).canonicalPath();
    const QString fits = pathOfBytes(base, 1001, 'a');
    QDir().mkpath(fits + "/hts-cache");
    write(fits + "/hts-cache/cookies.txt", "x");
    expect(copyCookiesIntoProject(fits + "/hts-cache/cookies.txt", fits).value_or(QString()).toUtf8().size() == 1023,
           "a 1023-byte copy path is used");
    const QString tooLong = pathOfBytes(base, 1002, QChar(0xe9));
    expect(tooLong.size() + 22 < 1024 && !copyCookiesIntoProject(chosen, tooLong), "a copy path of 1024 bytes fails");

    QFile::setPermissions(chosen, QFileDevice::Permissions());
    if (!QFile(chosen).open(QIODevice::ReadOnly)) {
        expect(!copyCookiesIntoProject(chosen, tmp.filePath("other")), "an unreadable file fails");
    }
    QFile::setPermissions(chosen, QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    return failures != 0;
}
