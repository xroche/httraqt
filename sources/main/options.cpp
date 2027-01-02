/***************************************************************************
 * C++ Implementation:                                                     *
 * Copyright (C) 2012-2017 by Eduard Kalinowski                            *
 * Germany, Lower Saxony, Hanover                                          *
 * eduard_kalinowski@yahoo.de                                              *
 *                                                                         *
 * HTTraQt is free software; may be distributed and/or modified under the  *
 * terms of the GNU General Public License version 3 as published by the   *
 * Free Software Foundation and appearing in the file LICENSE_GPLv3        *
 * included in the packaging of this file.                                 *
 *                                                                         *
 * This program is distributed in the hope that it will be useful,         *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of          *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the           *
 * GNU General Public License for more details.                            *
 *                                                                         *
 * You should have received a copy of the GNU Lesser General Public        *
 * License along with HTTraQt. If not, see  http://www.gnu.org/licenses    *
 ***************************************************************************/

#include <QDir>
#include <QLocale>
#include <QRegularExpression>
#include <QDebug>
#include <QHash>
#include <algorithm>
#include <climits>
#include <cfloat>
#include <cmath>

#include <htsstrings.h>
#include "includes/options.h"
#include "includes/cmdquote.h"
#include "includes/acceptrows.h"
#include "includes/proxyfield.h"
#include "includes/scanrules.h"
#include "version.h"

// init of static object
QMap<QString, QVariant> cOptions::prOptions;

// Byte counts above 2^53 lose precision in a double and overflow the casts below.
static const double maxLimitBytes = 9007199254740992.0;

// Converts a limit in MB to bytes, at most max, or gives -1 when the limit is unset or not finite.
static qint64 limitBytes(double mb, double max = maxLimitBytes)
{
    if (!std::isfinite(mb) || mb < 0) {
        return -1;
    }

    return qRound64(std::min(mb * 1048576.0, max));
}

// Gives the limit in bytes, or -1 when it is zero or unset.
static qint64 engineLimit(double mb, double max = maxLimitBytes)
{
    const qint64 bytes = limitBytes(mb, max);
    return bytes > 0 ? bytes : -1;
}


void cOptions::SetProfile(const QString &variName, double val)
{
    if (variName.length() < 1) {
        return;
    }

    QVariant tmp = prOptions.value(variName);

    if (tmp.typeId() != QMetaType::Double) {
        qDebug() << "Wrong type, setProfile()" << variName << "was expected DOUBLE!";
        return;
    }

    prOptions[variName] = val;
}



void cOptions::SetProfile(const QString &variName, const QVariant &val)
{
    if (variName.length() < 1) {
        return;
    }

    prOptions[variName] = val;
}


void cOptions::SetProfile(const QString &variName, int val)
{
    if (variName.length() < 1) {
        return;
    }

    QVariant tmp = prOptions.value(variName);

    if (tmp.typeId() == QMetaType::LongLong) {
        prOptions[variName] = qlonglong(val);
        return;
    }

    if (tmp.typeId() != QMetaType::Int) {
        qDebug() << "Wrong type, setProfile()" << variName << "was expected INTEGER!";
        return;
    }

    prOptions[variName] = val;
}


void  cOptions::SetProfile(const QString &variName, const QString &val)
{
    if (variName.length() < 1) {
        return;
    }

    QVariant tmp = prOptions.value(variName);

    if (tmp.typeId() != QMetaType::QString) {
        qDebug() << "Wrong type, setProfile()" << variName << "was expected TEXT!";
        return;
    }

    prOptions[variName] = val;
}


QVariant cOptions::GetProfile(const QString &variName)
{
    if (profileReads != nullptr) {
        *profileReads << variName;
    }

    if (variName.length() < 1) {
        return -1;
    }

    return prOptions.value(variName);
}


void cOptions::GetProfile(const QString &variName, double &val)
{
    if (profileReads != nullptr) {
        *profileReads << variName;
    }

    bool ok = false;

    // A value read from a profile may be a string.
    val = prOptions.value(variName).toDouble(&ok);

    if (!ok) {
        qDebug() << "Wrong type, getProfile()" << variName << "was expected DOUBLE!";
        val = -1.0;
    }
}


void cOptions::GetProfile(const QString &variName, int &val)
{
    if (profileReads != nullptr) {
        *profileReads << variName;
    }

    bool ok = false;

    val = prOptions.value(variName).toInt(&ok);

    if (!ok) {
        qDebug() << "Wrong type, getProfile()" << variName << "was expected INTEGER!";
    }
}


void cOptions::GetProfile(const QString &variName, QString &val)
{
    if (profileReads != nullptr) {
        *profileReads << variName;
    }

    if (variName.length() < 1) {
        return;
    }

    QVariant tmp = prOptions.value(variName);

    if (tmp.typeId() != QMetaType::QString) {
        qDebug() << "Wrong type, getProfile()" << variName << "was expected TEXT!";
        return;
    }

    val = tmp.toString();
}


// The engine drops a User-Agent or footer holding a control character.
static QString oneLine(QString s)
{
    for (QChar &c : s) {
        if (c.unicode() < 0x20) {
            c = QLatin1Char(' ');
        }
    }

    return s;
}


QString cOptions::userAgent()
{
    QString st, os;
    GetProfile("BrowserID", st);
    GetProfile("osID", os);
    st.replace("%s", os);
    return oneLine(st);
}


QString cOptions::uiAcceptLanguage() const
{
    // The catalogs give "zh_TW" or "pt_BR", and "zh" for simplified Chinese.
    const QString tag = selectedLang == "zh" ? QString("zh-CN") : QString(selectedLang).replace('_', '-');
    // As WinHTTrack: the UI language, then English, then any language.
    return tag.isEmpty() || tag == "en" ? QString("en, *") : tag + ", en, *";
}


// The engine's profile reader reads no exponent, and the engine keeps the rate in a float.
static QString connRate(double rate)
{
    return QString::number(qMin(rate, static_cast<double>(FLT_MAX)), 'f', QLocale::FloatingPointShortest);
}


QList<QPair<QString, QString> > cOptions::profileEntries(bool gl)
{
    QList<QPair<QString, QString> > entries;
    entries << qMakePair(QString("Charset"), QString("UTF-8"));
    entries << qMakePair(QString("ProfileFormat"), QString("1"));

    for (QMap<QString, QVariant>::const_iterator iopt = prOptions.constBegin(); iopt != prOptions.constEnd(); ++iopt) {
        const QString &key = iopt.key();
        const OptionSpec *o = optionSpec(key);
        QString v;

        if (o == nullptr || key == "ISO9660" || (gl && (o->flags & OptionSpec::ProjectOnly) != 0)) {
            continue;
        }

        if (key == "UserID") {
            v = userAgent();
        } else if (key == "Footer") {
            v = oneLine((*iopt).toString());
        } else if (o->type == OptionType::Text) {
            v = key == "Proxy" || key == "AcceptLanguage" ? (*iopt).toString().trimmed()
                : (*iopt).toString().replace("\r\n", "\n").replace('\n', "\r\n"); // the loader's LF back to WinHTTrack's CRLF
        } else if (o->type == OptionType::Rate) {
            const double rate = (*iopt).toDouble();
            v = rate >= 0 ? connRate(rate) : QString();
        } else if (o->type == OptionType::Megabytes) {
            // The engine refuses a rate above INT_MAX rather than capping it.
            const double max = key == "MaxRate" ? INT_MAX : maxLimitBytes;
            const qint64 bytes = limitBytes((*iopt).toDouble(), max);
            v = bytes >= 0 ? QString::number(bytes) : QString();
        } else if (o->type == OptionType::Int) {
            int n = (*iopt).toInt();

            if (key == "Dos") { // WinHTTrack keeps the ISO 9660 box in bit 1
                n = (n > 0 ? 1 : 0) | (prOptions.value("ISO9660").toInt() > 0 ? 2 : 0);
            }

            v = n != -1 ? QString::number(n) : QString();
        } else { // LongLong
            const qlonglong n = (*iopt).toLongLong();
            v = n != -1 ? QString::number(n) : QString();
        }

        profile_code(v);
        entries << qMakePair(key, v);
    }

    return entries;
}


void cOptions::saveOptions(QSettings *s, bool gl)
{
    const QString st = userAgent();

    if (st.length() > 0) {
        SetProfile("UserID", st);
    }

    const QList<QPair<QString, QString> > entries = profileEntries(gl);

    for (const QPair<QString, QString> &e : entries) {
        s->setValue(e.first, e.second);
    }

    // QSettings keeps the keys a file already has.
    for (const char *old : {"ISO9660", "ProxyPort", "Debug", "ProxyLogin", "ProxyPass"}) {
        s->remove(old);
    }

    if (gl) {
        s->remove("CurrentAction");
    }

    s->sync();
}


QByteArray cOptions::profileText()
{
    QByteArray text;
    const QList<QPair<QString, QString> > entries = profileEntries(true); // URLs go on the command line

    for (const QPair<QString, QString> &e : entries) {
        text += (e.first + "=" + e.second + "\r\n").toUtf8();
    }

    return text;
}


void cOptions::profile_code(QString &from)
{
    QString to;

    for (const QChar c : from) {
        if (c == QLatin1Char('%')) {
            to += "%%";
        } else if (c == QLatin1Char('\r')) {
            to += "%0d";
        } else if (c == QLatin1Char('\n')) {
            to += "%0a";
        } else if (c == QLatin1Char('\t')) {
            to += "%09";
        } else {
            to += c;
        }
    }

    from = to;
}


void cOptions::profile_decode(QString &from)
{
    QString to;

    for (int i = 0; i < from.length(); i++) {
        if (from.at(i) == QLatin1Char('%') && i + 1 < from.length()) {
            if (from.at(i + 1) == QLatin1Char('%')) {
                to += QLatin1Char('%');
                i++;
                continue;
            }

            const QString hex = from.mid(i + 1, 2).toLower();
            const char c = hex == "0d" ? '\r' : hex == "0a" ? '\n' : hex == "09" ? '\t' : hex == "3d" ? '=' : 0;

            if (c != 0) {
                to += QLatin1Char(c);
                i += 2;
                continue;
            }
        }

        to += from.at(i);
    }

    from = to;
}



void cOptions::loadOptions(QSettings *s)
{
    initOptions();

    for (const OptionSpec &o : optionSpecs()) {
        QVariant &val = prOptions[o.key];

        switch (o.type) {
            case OptionType::Text: {
                QString tStr = s->value(o.key, val.toString()).toString();
                profile_decode(tStr);
                tStr.replace("\r\n", "\n"); // the dialogs use LF
                val = tStr;
                break;
            }

            case OptionType::Megabytes:
            case OptionType::Rate: {
                bool iOk;
                const double bytes = s->value(o.key, val.toDouble()).toDouble(&iOk);

                if (iOk == true && std::isfinite(bytes) && bytes >= 0) {
                    val = o.type == OptionType::Rate ? bytes : bytes / 1048576.0;
                } else {
                    val = -1.0;
                }

                break;
            }

            case OptionType::Int: {
                bool iOk;
                const int tInt = s->value(o.key, val.toInt()).toString().toInt(&iOk); // QVariant::toInt() wraps past 32 bits

                if (iOk == true) {
                    val = tInt; // overwrite the default value if right
                }

                break;
            }

            case OptionType::LongLong: {
                bool iOk;
                const qlonglong n = s->value(o.key, val.toLongLong()).toString().toLongLong(&iOk);

                if (iOk == true) {
                    val = n;
                }

                break;
            }
        }
    }

    // WinHTTrack keeps the whole agent in UserID, so show and send it.
    if (s->contains("UserID") && prOptions["UserID"].toString() != userAgent()) {
        prOptions["BrowserID"] = prOptions["UserID"];
    }

    // Older HTTraQt versions wrote these keys under other names.
    static const char *const renamed[][2] = {{"Port", "ProxyPort"}, {"DebugMode", "Debug"}};

    for (const auto &r : renamed) {
        bool ok;
        const int n = s->value(r[1]).toString().toInt(&ok);

        if (!s->contains(r[0]) && ok) {
            prOptions[r[0]] = n;
        }
    }

    // Older HTTraQt versions kept the proxy login apart and never sent it.
    QString login = s->value("ProxyLogin").toString();
    QString pass = s->value("ProxyPass").toString();
    profile_decode(login);
    profile_decode(pass);
    ProxyParts proxy = splitProxy(prOptions["Proxy"].toString());

    if (proxy.login.isEmpty() && !login.isEmpty()) {
        proxy.login = login;
        proxy.pass = pass;
        prOptions["Proxy"] = joinProxy(proxy);
    }

    // As WinHTTrack's address field does, a port in the address moves to Port and wins.
    const HostPort hp = splitHostPort(withoutTypeScheme(proxy.host.trimmed(), prOptions["ProxyType"].toInt()));

    if (hp.host != proxy.host) {
        const QString loaded = prOptions["Proxy"].toString();
        prOptions["Proxy"] = editedProxy(loaded, {proxy.login, proxy.pass, hp.host});
    }

    if (hp.port > 0) {
        prOptions["Port"] = hp.port;
    }

    // HTTraQt 1.4 ran these options with other values than it showed, so load those.
    if (s->contains("BuildTopIndex") && !s->contains("ProfileFormat")) {
        if (prOptions["CheckType"].toInt() == 0) {
            prOptions["CheckType"] = 1;
        }

        // It saved an unset limit as 0.
        for (const OptionSpec &o : optionSpecs()) {
            if ((o.flags & OptionSpec::ZeroIsUnset) != 0 && prOptions[o.key].toDouble() == 0) {
                prOptions[o.key] = o.def;
            }
        }

        prOptions["UseHTTPProxyForFTP"] = 1;
        prOptions["WordIndex"] = 0;
        prOptions["NoQueryStrings"] = 0;
    }

    // WinHTTrack keeps the ISO 9660 box in bit 1 of Dos.
    const int dos = prOptions["Dos"].toInt();
    prOptions["Dos"] = (dos & 1) != 0 ? 1 : 0;

    if ((dos & 2) != 0) {
        prOptions["ISO9660"] = 1;
    }
}


QStringList cOptions::liveOptionArgs()
{
    // Unset fields take the engine's default, as on the command line.
    httrackp *def = hts_create_opt();
    QStringList args;
    int n;
    double nf;
    auto onOff = [&args](const char *name, bool on) {
        args << QString(name) + (on ? "" : "0");
    };

    GetProfile("Test", n);
    onOff("-t", n == 1);
    GetProfile("ParseAll", n);
    onOff("-%P", n == 1);
    GetProfile("Near", n);
    onOff("-n", n == 1);
    GetProfile("NoErrorPages", n);
    onOff("-o", n <= 0);
    GetProfile("NoExternalPages", n);
    onOff("-x", n != 0);
    GetProfile("NoPurgeOldFiles", n);
    onOff("-X", n == 0);

    int hostcontrol = 0;
    GetProfile("RemoveTimeout", n);
    hostcontrol += n > 0 ? 1 : 0;
    GetProfile("RemoveRateout", n);
    hostcontrol += n > 0 ? 2 : 0;
    args << "-H" + QString::number(hostcontrol);

    GetProfile("Sockets", n);
    args << "-c" + QString::number(n >= 0 ? n : def->maxsoc);

    // 0 clears a limit.
    GetProfile("MaxOther", nf);
    const qint64 other = qMax(engineLimit(nf), static_cast<qint64>(0));
    GetProfile("MaxHtml", nf);
    const qint64 html = qMax(engineLimit(nf), static_cast<qint64>(0));
    args << "-m" + QString::number(other) + "," + QString::number(html);
    GetProfile("MaxAll", nf);
    args << "-M" + QString::number(qMax(engineLimit(nf), static_cast<qint64>(0)));
    args << "-G" + QString::number(qMax(GetProfile("MaxWait").toLongLong(), qlonglong(0)));
    GetProfile("MaxTime", n);
    args << "-E" + QString::number(qMax(n, 0));

    GetProfile("TimeOut", n);
    args << "-T" + QString::number(n >= 0 ? n : def->timeout); // WinHTTrack sends a typed 0
    GetProfile("RateOut", n);
    args << "-J" + QString::number(n >= 0 ? n : def->rateout);
    GetProfile("Retry", n);
    args << "-R" + QString::number(n >= 0 ? n : def->retry); // WinHTTrack sends -R0
    GetProfile("MaxRate", nf);
    const qint64 maxRate = limitBytes(nf, INT_MAX);
    args << "-A" + QString::number(maxRate >= 0 ? maxRate : def->maxrate);
    GetProfile("MaxConn", nf);
    args << "-%c" + (nf >= 0 ? connRate(nf) : QString::number(def->maxconn));

    const QString ua = userAgent();
    args << "-F " + (ua.length() > 0 ? ua : QString(StringBuff(def->user_agent)));

    hts_free_opt(def);
    return args;
}


QStringList cOptions::liveOptionKeys()
{
    QStringList keys;
    profileReads = &keys;
    liveOptionArgs();
    profileReads = nullptr;
    keys.removeDuplicates();
    return keys;
}


LiveReport cOptions::applyLiveOptions(httrackp *g_opt)
{
    return sendChangedOptions(liveApplied, liveOptionArgs(), [g_opt](const QString & arg) {
        return hts_set_live_option(g_opt, arg.toUtf8().constData());
    });
}


// Does @p w turn single-file on, in any spelling the engine takes (--single-file=on, -q%Z, -%Zs)?
static bool isSingleFile(const QString &w)
{
    static const QRegularExpression on("^(--single-file(=(?!0$|off$).*)?|--single-file-max-size(=.*)?|-(?!-)[^*/]*%Z(?!0).*)$");
    return on.match(w).hasMatch();
}


// Does @p args hold an option the engine refuses --clean-urls with?
static bool cleanUrlsRefused(const QStringList &args)
{
    static const QRegularExpression structure("^-N([0-9]+)$"); // a structure that drops the URL path

    for (const QString &w : args) {
        const QRegularExpressionMatch m = structure.match(w);

        if ((m.hasMatch() && m.captured(1).toInt() % 100 != 0) || w == "-L0" || w == "-L2" || isSingleFile(w)
                || w == "--mime-html" || w == "--mht" || w == "-%M" || w == "-%N0") {
            return true;
        }
    }

    return false;
}


QString cOptions::currentProjectDir() const
{
    return currentProject.isEmpty() ? QString() : currentWorkDir + "/" + currentProject;
}


QStringList cOptions::engineArguments(int num)
{
    static const char actions[] = "wWgY!/i";
    QStringList args;
    QString url, urllist;
    int n;

    GetProfile("CurrentUrl", url);
    GetProfile("CurrentURLList", urllist);
    urllist = urllist.trimmed();
    const QStringList urls = engineWords(url);

    if (num < 0 || num >= static_cast<int>(strlen(actions)) || (urls.isEmpty() && urllist.isEmpty())) {
        return args;
    }

    const QByteArray text = profileText();

    for (const QByteArray &line : text.split('\n')) {
        if (line.size() - 1 > 31999) { // the engine cuts it, maybe inside a scan rule
            return args;
        }
    }

    int argc = 0;
    char **argv = hts_winprofile_argv(text.constData(), text.size(), &argc);

    if (argv == nullptr) {
        return args;
    }

    const char action = actions[num];

    if (action != 'W') {
        args << "-q";
    }

    GetProfile("BuildTopIndex", n);
    args << (n == 0 ? "-%i0" : "-%i");

    if (action == '/') {
        args << "-i";
    } else if (action != '!') {
        args << QString("-") + action;
    }

    args << urls;

    if (urllist.length() > 0) {
        args << "-%L" << urllist;
    }

    static const QRegularExpression structure("^-N[0-9]*$");
    const int fromProfile = args.size();

    for (int i = 0; i < argc; i++) {
        const QString w = exactUtf8(argv[i]);

        if (action == '/' && w.startsWith("--cache=")) { // Continue trusts the cache
            args << "-C1";
        } else if (action == 'g' && structure.match(w).hasMatch()) { // -g saves no structure
            if (w == "-N") {
                i++; // the custom structure
            }
        } else {
            args << w;
        }
    }

    hts_winprofile_argv_free(argv);

    // The engine would refuse the whole mirror, so drop the profile's flag. A flag the user typed stays.
    const auto holdBack = [&args, fromProfile](const QString & flag) {
        for (int i = args.size() - 1; i >= fromProfile; i--) {
            if (args[i] == flag) {
                args.removeAt(i);
            }
        }
    };

    if (action == 'g' || cleanUrlsRefused(args)) { // -g saves with structure 1003
        holdBack("--clean-urls");
    }

    if (std::any_of(args.cbegin(), args.cend(), isSingleFile)) {
        holdBack("--manifest");
        holdBack("--mime-html");
    }

    if (!cookiesJar.isEmpty()) {
        args << "--cookies-file" << cookiesJar;
    }

    GetProfile("Sockets", n);
    maxProgressRows = n >= 0 ? n : 8;

    if (action == '!') {
        args << "--testlinks";
    } else if (action == 'Y') {
        args << "--mirrorlinks";
    }

    if (!currentProjectDir().isEmpty()) {
        args << "-O" << currentProjectDir() + "/";
    }

    return args;
}


bool cOptions::userStructureDropped()
{
    int build;
    GetProfile("Build", build);

    if (build != userStructureRow) {
        return false;
    }

    const QByteArray text = profileText();
    int argc = 0;
    char **argv = hts_winprofile_argv(text.constData(), text.size(), &argc);
    bool dropped = argv != nullptr;

    for (int i = 0; dropped && i + 1 < argc; i++) {
        dropped = qstrcmp(argv[i], "-N") != 0 || argv[i + 1][0] == '\0'; // "(none)" gives an empty format
    }

    hts_winprofile_argv_free(argv);
    return dropped;
}


QStringList cOptions::droppedProfileWords()
{
    const QByteArray text = profileText();
    char **dropped = nullptr;
    char **argv = hts_winprofile_argv_dropped(text.constData(), text.size(), nullptr, &dropped);
    QStringList words;

    for (char **w = dropped; w != nullptr && *w != nullptr; w++) {
        words << exactUtf8(*w);
    }

    hts_winprofile_argv_free(dropped);
    hts_winprofile_argv_free(argv);
    return words;
}


QString cOptions::cmdArgumentsOptions(int num)
{
    QStringList quoted;

    for (const QString &w : engineArguments(num)) {
        quoted << quoteCommandArg(w);
    }

    return quoted.join(QLatin1Char(' '));
}


QVariant cOptions::defaultOption(const QString &key)
{
    if (key == "AcceptLanguage") {
        return cOptions().uiAcceptLanguage();
    }

    const OptionSpec *o = optionSpec(key);
    return o != nullptr ? o->def : QVariant();
}


// Current browsers on the build platform send this OS.
#if defined(Q_OS_WIN)
static const char defaultOs[] = "Windows NT 10.0; Win64; x64";
#elif defined(Q_OS_MACOS)
static const char defaultOs[] = "Macintosh; Intel Mac OS X 10_15_7";
#else
static const char defaultOs[] = "X11; Linux x86_64";
#endif

const QVector<OptionSpec> &optionSpecs()
{
    // New projects take WinHTTrack's defaults.
    static const QVector<OptionSpec> specs = [] {
        QVector<OptionSpec> v = {
            {"Near", OptionType::Int, 0, OptionSpec::NoFlags},
            {"ParseAll", OptionType::Int, 1, OptionSpec::NoFlags},
            {"Test", OptionType::Int, 0, OptionSpec::NoFlags},
            {"HTMLFirst", OptionType::Int, 0, OptionSpec::NoFlags},
            {"Dos", OptionType::Int, 0, OptionSpec::NoFlags},
            {"ISO9660", OptionType::Int, 0, OptionSpec::NoFlags},
            {"NoErrorPages", OptionType::Int, 0, OptionSpec::NoFlags},
            {"NoExternalPages", OptionType::Int, 0, OptionSpec::NoFlags},
            {"NoPwdInPages", OptionType::Int, 0, OptionSpec::NoFlags},
            {"NoQueryStrings", OptionType::Int, 0, OptionSpec::NoFlags},
            {"NoPurgeOldFiles", OptionType::Int, 0, OptionSpec::NoFlags},
            {"CleanUrls", OptionType::Int, 0, OptionSpec::NoFlags},
            {"KeepExtension", OptionType::Int, 0, OptionSpec::NoFlags},
            {"Build", OptionType::Int, 0, OptionSpec::NoFlags},
            {
                "WildCardFilters", OptionType::Text, "+*.png +*.gif +*.jpg +*.jpeg +*.webp +*.avif +*.svg +*.css +*.js"
                " +*.woff2 +*.woff +*.ttf +*.otf +*.mp4 +*.webm -ad.doubleclick.net/* -mime:application/foobar", OptionSpec::NoFlags
            },
            {"Depth", OptionType::Int, -1, OptionSpec::NoFlags},
            {"ExtDepth", OptionType::Int, -1, OptionSpec::NoFlags},
            {"CurrentAction", OptionType::Int, 0, OptionSpec::ProjectOnly},
            {"MaxHtml", OptionType::Megabytes, -1.0, OptionSpec::NoFlags},
            {"MaxOther", OptionType::Megabytes, -1.0, OptionSpec::NoFlags},
            {"MaxAll", OptionType::Megabytes, -1.0, OptionSpec::ZeroIsUnset},
            {"MaxWait", OptionType::LongLong, qlonglong(-1), OptionSpec::ZeroIsUnset},
            {"MaxTime", OptionType::Int, -1, OptionSpec::ZeroIsUnset},
            {"MaxRate", OptionType::Megabytes, -1.0, OptionSpec::ZeroIsUnset},
            {"MaxConn", OptionType::Rate, -1.0, OptionSpec::ZeroIsUnset},
            {"MaxLinks", OptionType::Int, -1, OptionSpec::ZeroIsUnset},
            {"Proxy", OptionType::Text, "", OptionSpec::NoFlags},
            {"ProxyType", OptionType::Int, 0, OptionSpec::NoFlags},
            {"CurrentUrl", OptionType::Text, "", OptionSpec::ProjectOnly},
            {"CurrentURLList", OptionType::Text, "", OptionSpec::ProjectOnly},
            {"Category", OptionType::Text, "", OptionSpec::NoFlags},
            {"BuildString", OptionType::Text, "%h%p/%n%q.%t", OptionSpec::NoFlags},
            {"UseHTTPProxyForFTP", OptionType::Int, 1, OptionSpec::NoFlags},
            {"PrimaryScan", OptionType::Int, 3, OptionSpec::NoFlags},
            {"DebugMode", OptionType::Int, 0, OptionSpec::NoFlags},
            {"UserID", OptionType::Text, HTS_DEFAULT_USER_AGENT, OptionSpec::NoFlags},
            {"BrowserName", OptionType::Text, "Other", OptionSpec::NoFlags},
            {"BrowserID", OptionType::Text, HTS_DEFAULT_USER_AGENT, OptionSpec::NoFlags},
            {"osID", OptionType::Text, defaultOs, OptionSpec::NoFlags},
            {"Travel", OptionType::Int, 1, OptionSpec::NoFlags},
            {"GlobalTravel", OptionType::Int, 0, OptionSpec::NoFlags},
            {"RewriteLinks", OptionType::Int, 0, OptionSpec::NoFlags},
            {"Footer", OptionType::Text, HTS_DEFAULT_FOOTER, OptionSpec::NoFlags},
            {"Cache", OptionType::Int, 1, OptionSpec::NoFlags},
            {"TimeOut", OptionType::Int, -1, OptionSpec::ZeroIsUnset},
            {"Sockets", OptionType::Int, -1, OptionSpec::NoFlags},
            {"Retry", OptionType::Int, -1, OptionSpec::ZeroIsUnset},
            {"KeepAlive", OptionType::Int, 1, OptionSpec::NoFlags},
            {"RemoveTimeout", OptionType::Int, 0, OptionSpec::NoFlags},
            {"RemoveRateout", OptionType::Int, 0, OptionSpec::NoFlags},
            {"RateOut", OptionType::Int, -1, OptionSpec::ZeroIsUnset},
            {"StoreAllInCache", OptionType::Int, 0, OptionSpec::NoFlags},
            {"Warc", OptionType::Int, 0, OptionSpec::NoFlags},
            {"WarcFile", OptionType::Text, "", OptionSpec::NoFlags},
            {"WarcCdx", OptionType::Int, 0, OptionSpec::NoFlags},
            {"CheckCert", OptionType::Int, 0, OptionSpec::NoFlags},
            {"BrowserHeaders", OptionType::Int, 1, OptionSpec::NoFlags},
            {"Utf8Conversion", OptionType::Int, 1, OptionSpec::NoFlags},
            {"NoCompression", OptionType::Int, 0, OptionSpec::NoFlags},
            {"FromEmail", OptionType::Text, "", OptionSpec::NoFlags},
            {"BindAddress", OptionType::Text, "", OptionSpec::NoFlags},
            {"IPVersion", OptionType::Int, 0, OptionSpec::NoFlags},
            {"Mptcp", OptionType::Int, 0, OptionSpec::NoFlags},
            {"SingleFile", OptionType::Int, 0, OptionSpec::NoFlags},
            {"SingleFileMaxSize", OptionType::Text, "", OptionSpec::NoFlags},
            {"Sitemap", OptionType::Int, 0, OptionSpec::NoFlags},
            {"SitemapUrl", OptionType::Text, "", OptionSpec::NoFlags},
            {"PauseFiles", OptionType::Text, "", OptionSpec::NoFlags},
            {"KeepWww", OptionType::Int, 0, OptionSpec::NoFlags},
            {"KeepSlashes", OptionType::Int, 0, OptionSpec::NoFlags},
            {"KeepQueryOrder", OptionType::Int, 0, OptionSpec::NoFlags},
            {"MailIndex", OptionType::Int, 0, OptionSpec::NoFlags},
            {"Changes", OptionType::Int, 0, OptionSpec::NoFlags},
            {"OtherHeaders", OptionType::Text, "", OptionSpec::NoFlags},
            {"AcceptLanguage", OptionType::Text, "", OptionSpec::NoFlags},
            {"DefaultReferer", OptionType::Text, "", OptionSpec::NoFlags},
            {"MaxRetryAfter", OptionType::Text, "", OptionSpec::NoFlags},
            {"StripQuery", OptionType::Text, "", OptionSpec::NoFlags},
            {"HostAlias", OptionType::Text, "", OptionSpec::NoFlags},
            {"CookiesFile", OptionType::Text, "", OptionSpec::NoFlags},
            {"Wacz", OptionType::Int, 0, OptionSpec::NoFlags},
            {"WarcMaxSize", OptionType::Text, "", OptionSpec::NoFlags},
            {"Manifest", OptionType::Int, 0, OptionSpec::NoFlags},
            {"Events", OptionType::Int, 0, OptionSpec::NoFlags},
            {"TypeCheck", OptionType::Int, 1, OptionSpec::NoFlags},
            {"NoRecatch", OptionType::Int, 0, OptionSpec::NoFlags},
            {"Log", OptionType::Int, 1, OptionSpec::NoFlags},
            {"Index", OptionType::Int, 1, OptionSpec::NoFlags},
            {"BuildTopIndex", OptionType::Int, 1, OptionSpec::NoFlags},
            {"WordIndex", OptionType::Int, 0, OptionSpec::NoFlags},
            {"LogType", OptionType::Int, 0, OptionSpec::NoFlags},
            {"URLHack", OptionType::Int, 1, OptionSpec::NoFlags},
            {"Cookies", OptionType::Int, 1, OptionSpec::NoFlags},
            {"UpdateHack", OptionType::Int, 1, OptionSpec::NoFlags},
            {"ParseJava", OptionType::Int, 1, OptionSpec::NoFlags},
            {"TolerantRequests", OptionType::Int, 0, OptionSpec::NoFlags},
            {"HTTP10", OptionType::Int, 0, OptionSpec::NoFlags},
            {"CheckType", OptionType::Int, 1, OptionSpec::NoFlags},
            {"FollowRobotsTxt", OptionType::Int, 2, OptionSpec::NoFlags},
            {"Port", OptionType::Int, -1, OptionSpec::NoFlags},
        };

        for (const char *kind : acceptRows()) {
            v.append({acceptProfileKey(kind), OptionType::Text, "", OptionSpec::OptionSpec::NoFlags});
        }

        for (int j = 1; j <= 8; ++j) {
            v.append({"MIMEDefsMime" + QString::number(j), OptionType::Text, "", OptionSpec::OptionSpec::NoFlags});
            v.append({"MIMEDefsExt" + QString::number(j), OptionType::Text, "", OptionSpec::OptionSpec::NoFlags});
        }

        return v;
    }();
    return specs;
}


const OptionSpec *optionSpec(const QString &key)
{
    static const QHash<QString, const OptionSpec *> byKey = [] {
        QHash<QString, const OptionSpec *> h;

        for (const OptionSpec &o : optionSpecs()) {
            h.insert(o.key, &o);
        }

        return h;
    }();
    return byKey.value(key);
}


void cOptions::initOptions()
{
    for (const OptionSpec &o : optionSpecs()) {
        prOptions[o.key] = o.def;
    }

    // As in WinHTTrack, only an absent key gets it, and a saved empty value sends none.
    prOptions["AcceptLanguage"] = uiAcceptLanguage();
}




