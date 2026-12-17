// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cstdio>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include "cookiesjar.h"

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

int main()
{
    QTemporaryDir tmp;
    expect(tmp.isValid(), "a temporary folder");
    const QString project = tmp.filePath("my proj");
    const QString jar = cookiesJarPath(project);

    expect(jar == project + "/hts-cache/cookies.txt", "the copy is in the project's hts-cache");
    expect(cookiesJarPath(QString()).isEmpty(), "no project has no copy");

    const QString chosen = tmp.filePath("mine.txt");
    write(chosen, "one\n");
    expect(copyCookiesJar(chosen, jar) && read(jar) == "one\n", "the first copy makes hts-cache");
    write(chosen, "two\n");
    expect(copyCookiesJar(chosen, jar) && read(jar) == "two\n", "each mirror copies afresh");
    expect(read(chosen) == "two\n", "the chosen file is left alone");

    expect(copyCookiesJar(jar, jar) && read(jar) == "two\n", "choosing the copy itself keeps it");
    expect(copyCookiesJar(project + "/./hts-cache/cookies.txt", jar) && read(jar) == "two\n", "another spelling of the copy keeps it");

    expect(!copyCookiesJar(tmp.filePath("absent.txt"), jar), "a missing file fails");
    expect(!copyCookiesJar(tmp.path(), jar), "a folder fails");
    expect(!copyCookiesJar(chosen, QString()), "no project fails");
    write(tmp.filePath("file"), "x");
    expect(!copyCookiesJar(chosen, cookiesJarPath(tmp.filePath("file"))), "a project that is a file fails");

    return failures != 0;
}
