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
#include <QRegularExpression>
#include <QDebug>
#include <algorithm>
#include <climits>
#include <cmath>

#include <htsstrings.h>
#include "includes/options.h"
#include "includes/cmdquote.h"
#include "includes/acceptrows.h"
#include "includes/proxyfield.h"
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

    QVariant tmp = prOptions[variName];

    if (tmp.typeId() != QMetaType::Double) {
        qDebug() << "Wrong type, setProfile()" << variName << "was expected DOUBLE!";
        return;
    }

    //     tmp = val;
    prOptions[variName] = val;
}



void cOptions::SetProfile(const QString &variName, const QVariant &val)
{
    if (variName.length() < 1) {
        return;
    }

    //     tmp = val;
    prOptions[variName] = val;
}


void cOptions::SetProfile(const QString &variName, int val)
{
    if (variName.length() < 1) {
        return;
    }

    QVariant tmp = prOptions[variName];

    if (tmp.typeId() != QMetaType::Int) {
        qDebug() << "Wrong type, setProfile()" << variName << "was expected INTEGER!";
        return;
    }

    //     tmp.value = val;
    prOptions[variName] = val;
}


void  cOptions::SetProfile(const QString &variName, const QString &val)
{
    if (variName.length() < 1) {
        return;
    }

    QVariant tmp = prOptions[variName];

    if (tmp.typeId() != QMetaType::QString) {
        qDebug() << "Wrong type, setProfile()" << variName << "was expected TEXT!";
        return;
    }

    //     tmp.value = val;
    prOptions[variName] = val;
}


QVariant cOptions::GetProfile(const QString &variName)
{
    if (variName.length() < 1) {
        return -1;
    }

    return prOptions[variName];
}


void cOptions::GetProfile(const QString &variName, double &val)
{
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
    bool ok = false;

    val = prOptions.value(variName).toInt(&ok);

    if (!ok) {
        qDebug() << "Wrong type, getProfile()" << variName << "was expected INTEGER!";
    }
}


void cOptions::GetProfile(const QString &variName, QString &val)
{
    if (variName.length() < 1) {
        return;
    }

    QVariant tmp = prOptions[variName];

    if (tmp.typeId() != QMetaType::QString) {
        qDebug() << "Wrong type, getProfile()" << variName << "was expected TEXT!";
        return;
    }

    val = tmp.toString();
}


QString cOptions::userAgent()
{
    QString st, os;
    GetProfile("BrowserID", st);
    GetProfile("osID", os);
    st.replace("%s", os);
    // A line break would add a header to every request.
    st.replace(QLatin1Char('\t'), QLatin1Char(' '));
    st.replace(QLatin1Char('\r'), QLatin1Char(' '));
    st.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return st;
}


QString cOptions::uiAcceptLanguage() const
{
    // The catalogs give "zh_TW" or "pt_BR", and "zh" for simplified Chinese.
    const QString tag = selectedLang == "zh" ? QString("zh-CN") : QString(selectedLang).replace('_', '-');
    return tag.isEmpty() || tag == "en" ? tag : tag + ",en";
}


// HTTraQt runs these at 0 with the engine default, so 0 is saved as unset.
static const QStringList zeroIsUnset = {"MaxAll", "MaxRate", "MaxWait", "MaxTime", "MaxConn", "MaxLinks", "TimeOut", "Retry", "RateOut"};


QList<QPair<QString, QString> > cOptions::profileEntries(bool gl)
{
    QList<QPair<QString, QString> > entries;
    entries << qMakePair(QString("Charset"), QString("UTF-8"));
    entries << qMakePair(QString("ProfileFormat"), QString("1"));

    for (QMap<QString, QVariant>::const_iterator iopt = prOptions.constBegin(); iopt != prOptions.constEnd(); ++iopt) {
        const QString key = iopt.key();
        QString v;

        if ((gl == true && (key == "CurrentUrl" || key == "CurrentURLList")) || key == "ISO9660") {
            continue;
        }

        if (key == "UserID") {
            v = userAgent();
        } else if (key == "Proxy" || key == "AcceptLanguage") {
            v = (*iopt).toString().trimmed();
        } else if ((*iopt).typeId() == QMetaType::QString) {
            v = (*iopt).toString();
        } else if ((*iopt).typeId() == QMetaType::Double) {
            // The engine refuses a rate above INT_MAX rather than capping it.
            const double max = key == "MaxRate" ? INT_MAX : maxLimitBytes;
            const qint64 bytes = zeroIsUnset.contains(key) ? engineLimit((*iopt).toDouble(), max) : limitBytes((*iopt).toDouble(), max);
            v = bytes >= 0 ? QString::number(bytes) : QString();
        } else if ((*iopt).typeId() == QMetaType::Int) {
            int n = (*iopt).toInt();

            if (key == "Dos") { // WinHTTrack keeps the ISO 9660 box in bit 1
                n = (n > 0 ? 1 : 0) | (prOptions.value("ISO9660").toInt() > 0 ? 2 : 0);
            } else if (key == "Sockets" && n < 0) { // as liveOptionArgs()
                n = 8;
            } else if (n == 0 && zeroIsUnset.contains(key)) {
                n = -1;
            }

            v = n != -1 ? QString::number(n) : QString();
        } else {
            continue;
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

    s->sync();
}


QByteArray cOptions::profileText()
{
    QByteArray text;
    const QList<QPair<QString, QString> > entries = profileEntries(true); // URLs go on the command line

    for (const QPair<QString, QString> &e : entries) {
        // The engine refuses a whole profile holding a flag it cannot honour.
        if (e.first == "CheckCert" && !canCheckCert()) {
            continue;
        }

        text += (e.first + "=" + e.second + "\r\n").toUtf8();
    }

    return text;
}


bool cOptions::canCheckCert()
{
#ifdef HTTRACK_VERSION_NUMBER
    return hts_check_option("--check-cert") == HTS_LIVE_OK;
#else
    return true;
#endif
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
    //     qDebug() << "load";

    for (QMap<QString, QVariant>::iterator iopt = prOptions.begin(); iopt != prOptions.end(); ++iopt) {
        if ((*iopt).typeId() == QMetaType::QString) {
            QString tStr;
            tStr = s->value(iopt.key(), (*iopt).toString()).toString();
            profile_decode(tStr);
            tStr.replace("\r\n", "\n"); // the dialogs use LF
            (*iopt) = tStr;

            continue;
        }

        if ((*iopt).typeId() == QMetaType::Double) {
            bool iOk;
            const double bytes = s->value(iopt.key(), (*iopt).toDouble()).toDouble(&iOk);

            if (iOk == true && std::isfinite(bytes) && bytes >= 0) {
                (*iopt) = bytes / 1048576.0;
            } else {
                (*iopt) = -1.0;
            }

            continue;
        }

        if ((*iopt).typeId() == QMetaType::Int) {
            int tInt;
            bool iOk;
            tInt = s->value(iopt.key(), (*iopt).toInt()).toInt(&iOk);

            if (iOk == true) {
                (*iopt) = tInt; // overwrite the default value if right
            }

            continue;
        }
    }

    // Older HTTraQt versions wrote these keys under other names.
    static const char *const renamed[][2] = {{"Port", "ProxyPort"}, {"DebugMode", "Debug"}};

    for (const auto &r : renamed) {
        bool ok;
        const int n = s->value(r[1]).toInt(&ok);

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

    // HTTraQt 1.4 ran these four options with other values than it showed, so load those.
    if (s->contains("BuildTopIndex") && !s->contains("ProfileFormat")) {
        if (prOptions["CheckType"].toInt() == 0) {
            prOptions["CheckType"] = 1;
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


#ifdef HTTRACK_VERSION_NUMBER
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
    args << "-c" + QString::number(n >= 0 ? n : 8);

    // 0 clears a limit.
    GetProfile("MaxOther", nf);
    const qint64 other = qMax(engineLimit(nf), (qint64)0);
    GetProfile("MaxHtml", nf);
    const qint64 html = qMax(engineLimit(nf), (qint64)0);
    args << "-m" + QString::number(other) + "," + QString::number(html);
    GetProfile("MaxAll", nf);
    args << "-M" + QString::number(qMax(engineLimit(nf), (qint64)0));
    GetProfile("MaxWait", n);
    args << "-G" + QString::number(qMax(n, 0));
    GetProfile("MaxTime", n);
    args << "-E" + QString::number(qMax(n, 0));

    GetProfile("TimeOut", n);
    args << "-T" + QString::number(n > 0 ? n : def->timeout);
    GetProfile("RateOut", n);
    args << "-J" + QString::number(n > 0 ? n : def->rateout);
    GetProfile("Retry", n);
    args << "-R" + QString::number(n > 0 ? n : def->retry);
    GetProfile("MaxRate", nf);
    const qint64 maxRate = engineLimit(nf, INT_MAX);
    args << "-A" + QString::number(maxRate > 0 ? maxRate : def->maxrate);
    GetProfile("MaxConn", n);
    args << "-%c" + (n > 0 ? QString::number(n) : QString::number(def->maxconn));

    const QString ua = userAgent();
    args << "-F " + (ua.length() > 0 ? ua : QString(StringBuff(def->user_agent)));

    hts_free_opt(def);
    return args;
}


void cOptions::getOptStruct(httrackp *g_opt)
{
    for (const QString &arg : liveOptionArgs()) {
        switch (hts_set_live_option(g_opt, arg.toUtf8().constData())) {
            case HTS_LIVE_UNKNOWN:
            case HTS_LIVE_BAD_VALUE:
                qWarning() << "The engine refused the live option" << arg;
                break;

            case HTS_LIVE_OK:
            case HTS_LIVE_CLAMPED:
            case HTS_LIVE_NOT_LIVE:
                break;
        }
    }
}
#else
void cOptions::getOptStruct(httrackp *g_opt)
{
    httrackp *opt = hts_create_opt();

    opt->log = opt->errlog = NULL;

    // dévalider champs (non modifiés)
    opt->maxsite = -1;
    opt->maxfile_nonhtml = -1;
    opt->maxfile_html = -1;
    opt->maxsoc = -1;
    opt->nearlink = -1;
    opt->timeout = -1;
    opt->rateout = -1;
    opt->maxtime = -1;
    //     opt->check_type = 0;
    //     opt->mms_maxtime = -1;
    opt->maxrate = -1;
    StringClear(opt->user_agent);
    opt->retry = -1;
    opt->hostcontrol = -1;
    opt->errpage = -1;
    opt->travel = -1;
    opt->external = -1;
    opt->delete_old = -1;
    opt->parseall = -1;
    opt->delete_old = -1;
    opt->travel = 0;       // NOTE: NE SERA PRIS EN COMPTE QUE LE BIT 8

    int n;
    double nf;
    GetProfile("Test", n);

    if (n) {
        opt->travel |= 256;
    }

    //     GetProfile("CheckType", n);
    //     opt->check_type = n;

    GetProfile("ParseAll", n);

    if (n) {
        opt->parseall = 1;
    } else {
        opt->parseall = 0;
    }

    // near link,err page
    GetProfile("Near", n);

    if (n) {
        opt->nearlink = 1;
    } else {
        opt->nearlink = 0;
    }

    GetProfile("NoErrorPages", n);

    if (n) {
        opt->errpage = 1;
    } else {
        opt->errpage = 0;
    }

    GetProfile("NoExternalPages", n);

    if (n) {
        opt->external = 1;
    } else {
        opt->external = 0;
    }

    GetProfile("NoPurgeOldFiles", n);

    if (n) {
        opt->delete_old = 1;
    } else {
        opt->delete_old = 0;
    }


    // host control
    {
        int a = 0;
        GetProfile("RemoveTimeout", n);

        if (n > 0) {
            a += 1;
        }

        GetProfile("RemoveRateout", n);

        if (n > 0) {
            a += 2;
        }

        opt->hostcontrol = a;
    }

    // sockets
    GetProfile("Sockets", n);

    if (n >= 0) {
        opt->maxsoc = n;
        maxProgressRows = n;
    } else {
        maxProgressRows = 8;
        opt->maxsoc = 8;
    }

    // maxfile_nonhtml
    GetProfile("MaxOther", nf);
    opt->maxfile_nonhtml = engineLimit(nf);

    // maxfile_html
    GetProfile("MaxHtml", nf);
    opt->maxfile_html = engineLimit(nf);

    // maxsite
    GetProfile("MaxAll", nf);
    opt->maxsite = engineLimit(nf);

    // fragment
    GetProfile("MaxWait", n);

    if (n > 0) {
        opt->fragment = (qint64)n;
    } else {
        opt->fragment = -1;
    }

    // timeout
    GetProfile("TimeOut", n);

    if (n >= 0) {
        opt->timeout = n;
    } else {
        opt->timeout = -1;
    }

    // rateout
    GetProfile("RateOut", n);

    if (n != 0) {
        opt->rateout = n;
    } else {
        opt->rateout = -1;
    }

    // maxtime
    GetProfile("MaxTime", n);

    if (n > 0) {
        opt->maxtime = n;
    } else {
        opt->maxtime = -1;
    }

    // maxrate
    GetProfile("MaxRate", nf);
    opt->maxrate = (int)engineLimit(nf, INT_MAX);

    // max. connect
    GetProfile("MaxConn", n);

    if (n > 0) {
        opt->maxconn = n;
    } else {
        opt->maxconn = -1;
    }

    // retry
    GetProfile("Retry", n);

    if (n > 0) {
        opt->retry = n;
    } else {
        opt->retry = -1;
    }

    // user_agent
    const QString st = userAgent();

    if (st.length() > 0) {
        SetProfile("UserID", st);
        StringCopy(opt->user_agent, st.toLatin1().data());
    }

    if (g_opt != NULL) {
        copy_htsopt(opt, g_opt);
    }

    hts_free_opt(opt);
}


#endif


#ifdef HTTRACK_VERSION_NUMBER
QStringList cOptions::engineArguments(int num)
{
    static const char actions[] = "wWgY!/i";
    QStringList args;
    QString url, urllist, st;
    int n;

    GetProfile("CurrentUrl", url);
    GetProfile("CurrentURLList", urllist);
    const QStringList urls = url.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

    if (num < 0 || num >= (int) strlen(actions) || (urls.isEmpty() && urllist.isEmpty())) {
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

    for (int i = 0; i < argc; i++) {
        const QString w = QString::fromUtf8(argv[i]);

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

    if (!cookiesJar.isEmpty()) {
        args << "--cookies-file" << cookiesJar;
    }

#ifdef HTTRAQT_HAVE_BUNDLES

    if (!bundleDir.isEmpty()) {
        args << "--bundle-dir" << bundleDir;
    }

#endif

    GetProfile("Sockets", n);
    maxProgressRows = n >= 0 ? n : 8;

    GetProfile("AcceptLanguage", st);

    if (st.trimmed().isEmpty() && !uiAcceptLanguage().isEmpty()) {
        args << "-%l" << uiAcceptLanguage();
    }

    if (action == '!') {
        args << "--testlinks";
    } else if (action == 'Y') {
        args << "--mirrorlinks";
    }

    if (currentProject.length() > 0) {
        args << "-O" << currentWorkDir + "/" + currentProject + "/";
    }

    return args;
}


QString cOptions::cmdArgumentsOptions(int num)
{
    QStringList quoted;

    for (const QString &w : engineArguments(num)) {
        quoted << quoteCommandArg(w);
    }

    return quoted.join(QLatin1Char(' '));
}


#else
// Can the 3.52.0 builder send ST? The engine drops a profile value that is too long, a control byte,
// a leading '-' or "(none)", and 3.52.0 cannot quote '"'.
static bool oldBuilderValueOk(const QString &st, int maxBytes)
{
    static const QRegularExpression bad("[\\x00-\\x1f\"]|^-|^\\(none\\)$");

    return st.length() > 0 && st.toUtf8().size() < maxBytes && !st.contains(bad);
}


// Returns ST without the blanks the engine trims, which are fewer than QString::trimmed() drops.
static QString engineTrimmed(const QString &st)
{
    static const QRegularExpression ends("^[ \\t\\r\\n]+|[ \\t\\r\\n]+$");
    return QString(st).remove(ends);
}


// Would the engine file this Default value under a kind, as "image=..."?
static bool startsWithAcceptKind(const QString &st)
{
    const QString head = st.section('=', 0, 0);

    for (const char *const *k = hts_accept_kinds(); *k != nullptr; k++) {
        if (st.contains('=') && head == QLatin1String(*k)) {
            return true;
        }
    }

    return false;
}


// Is ST the MIN[:MAX] seconds --pause takes?
static bool pauseRangeOk(const QString &st)
{
    // At most 3 decimals, because the engine rounds longer ones differently and then refuses the range.
    static const QRegularExpression range("^([0-9]{1,5}(\\.[0-9]{0,3})?)(:([0-9]{1,5}(\\.[0-9]{0,3})?))?$");
    static const double maxPauseSeconds = 86400; // the engine's cap
    const QRegularExpressionMatch m = range.match(st);

    if (!m.hasMatch()) {
        return false;
    }

    const double min = m.captured(1).toDouble();
    const double max = m.captured(4).isEmpty() ? min : m.captured(4).toDouble();
    return min <= max && max <= maxPauseSeconds;
}


// Is ST a plain web address the 3.52.0 engine reads as typed? It also reads file: and %XX escapes.
static bool sitemapUrlOk(const QString &st)
{
    static const QRegularExpression webUrl("^(?i)(https?|ftp)://[^\\s\"%]+$");
    return st.contains(webUrl) && !st.contains("file:", Qt::CaseInsensitive) && oldBuilderValueOk(st, HTS_URLMAXSIZE);
}


QString cOptions::cmdArgumentsOptions(int num)
{
    QString st;
    int n;
    double nf;
    int n1;
    char choixdeb;
    int action;

    QString cmdOpt = "";
    action = num; //GetProfile("CurrentAction", action);

    QString array;
    array = "wWgY!/i";

    choixdeb = array.at(action).toLatin1();

    if (choixdeb != 'W') {
        cmdOpt += "-q ";
    }

    GetProfile("BuildTopIndex", n);

    if (n == 0) {
        cmdOpt += "-%i0 ";
    } else {
        cmdOpt += "-%i ";
    }

    if (choixdeb == '/') {
        cmdOpt += "-i ";
    } else if (choixdeb != '!') {
        cmdOpt += ("-" + QString(choixdeb) + " ");
    }

    QString url, urllist;
    GetProfile("CurrentUrl", url);
    url.replace("\n", " ");

    GetProfile("CurrentURLList", urllist);

    if (url.length() == 0 && urllist.length() == 0) {
        // nothong to download
        return "";
    }

    if (url.length() > 0) { // ersetzen!
        cmdOpt += " " + url + " ";//+"\"";
    }

    if (urllist.length() > 0) {
        cmdOpt += (" -%L " + quoteCommandArg(urllist) + " ");
    }

    GetProfile("Depth", n);

    if (n >= 0) {
        cmdOpt += ("-r" + QString::number(n) + " ");
    }

    GetProfile("ExtDepth", n);

    if (n >= 0) {
        cmdOpt += ("-%e" + QString::number(n) + " ");
    }

    if (choixdeb == '/') {
        cmdOpt += "-C1 ";
    } else {
        GetProfile("Cache", n);

        if (n == 0) {
            cmdOpt += "-C0 ";
        } else {
            cmdOpt += "-C2 ";
        }
    }

    GetProfile("NoRecatch", n);

    if (n != 0) {
        cmdOpt += "-%n ";
    }

    GetProfile("Test", n);

    if (n == 1) {
        cmdOpt += "-t ";
    }

    GetProfile("ParseAll", n);

    if (n == 1) {
        cmdOpt += "-%P ";
    } else {
        cmdOpt += "-%P0 ";
    }

    GetProfile("Near", n);

    if (n == 1) {
        cmdOpt += "-n ";
    }

    GetProfile("NoExternalPages", n);

    if (n != 0) {
        cmdOpt += "-x ";
    }

    GetProfile("NoPurgeOldFiles", n);

    if (n != 0) {
        cmdOpt += "-X0 ";
    }

    GetProfile("NoPwdInPages", n);

    if (n != 0) {
        cmdOpt += "-%x ";
    }

    GetProfile("NoQueryStrings", n);

    if (n == 1) {
        cmdOpt += "-%q0 ";
    }

    GetProfile("FollowRobotsTxt", n);

    if (n >= 0) {
        cmdOpt += ("-s" + QString::number(n) + " ");
    }

    GetProfile("Cookies", n);

    if (n == 0) {
        cmdOpt += "-b0 ";
    }

    GetProfile("CheckType", n);

    if (n >= 0) {
        cmdOpt += ("-u" + QString::number(n) + " ");
    }

    GetProfile("ParseJava", n);

    if (n == 0) {
        cmdOpt += "-j0 ";
    }

    GetProfile("StoreAllInCache", n);

    if (n != 0) {
        cmdOpt += "-k ";
    }

    // The name, the index and WACZ go out only with the WARC box, as in WinHTTrack.
    GetProfile("Warc", n);

    if (n != 0) {
        cmdOpt += "--warc ";
        GetProfile("WarcFile", st);
        st = st.trimmed();

        static const QRegularExpression pathChar("[/\\\\:]");

        if (oldBuilderValueOk(st, 1024) && !st.contains(pathChar)) {
            cmdOpt += "--warc-file " + quoteCommandArg(st) + " ";
        }

        GetProfile("WarcCdx", n);

        if (n != 0) {
            cmdOpt += "--warc-cdx ";
        }

        GetProfile("Wacz", n);

        if (n != 0) {
            cmdOpt += "--wacz ";
        }
    }

    GetProfile("CheckCert", n);

    if (n != 0 && n != -1) { // profileEntries() sends -1 as unset
        cmdOpt += "--check-cert ";
    }

    GetProfile("BrowserHeaders", n);

    if (n == 0) {
        cmdOpt += "--browser-headers=0 ";
    }

    GetProfile("Utf8Conversion", n);

    if (n == 0) {
        cmdOpt += "--utf8-conversion=0 ";
    }

    GetProfile("NoCompression", n);

    if (n != 0 && n != -1) {
        cmdOpt += "--disable-compression ";
    }

    GetProfile("IPVersion", n);

    if (n == 1) {
        cmdOpt += "--protocol=4 ";
    } else if (n == 2) {
        cmdOpt += "--protocol=6 ";
    }

    GetProfile("Mptcp", n);

    if (n == 1) {
        cmdOpt += "--mptcp ";
    } else if (n == 2) {
        cmdOpt += "--mptcp=0 ";
    }

    GetProfile("FromEmail", st);
    st = st.trimmed();

    if (oldBuilderValueOk(st, HTS_FROMEMAIL_MAXSIZE)) {
        cmdOpt += "--from " + quoteCommandArg(st) + " ";
    }

    GetProfile("BindAddress", st);
    st = st.trimmed();

    if (oldBuilderValueOk(st, HTS_BINDHOST_MAXSIZE)) {
        cmdOpt += "--bind " + quoteCommandArg(st) + " ";
    }

    GetProfile("KeepWww", n);

    if (n != 0 && n != -1) {
        cmdOpt += "--keep-www-prefix ";
    }

    GetProfile("KeepSlashes", n);

    if (n != 0 && n != -1) {
        cmdOpt += "--keep-double-slashes ";
    }

    GetProfile("KeepQueryOrder", n);

    if (n != 0 && n != -1) {
        cmdOpt += "--keep-query-order ";
    }

    GetProfile("MailIndex", n);

    if (n != 0 && n != -1) {
        cmdOpt += "--mime-html ";
    }

    GetProfile("Changes", n);

    if (n != 0 && n != -1) {
        cmdOpt += "--changes ";
    }

    GetProfile("SingleFile", n);

    if (n == 1) {
        cmdOpt += "--single-file ";
        GetProfile("SingleFileMaxSize", st);
        st = st.trimmed();
        bool ok = false;
        static const QRegularExpression digits("^[0-9]+$");
        const qint64 size = st.toLongLong(&ok);

        if (ok && size >= 1 && st.contains(digits)) {
            cmdOpt += "--single-file-max-size " + st + " ";
        }
    }

    GetProfile("Sitemap", n);

    if (n == 1) {
        GetProfile("SitemapUrl", st);
        st = st.trimmed();

        if (sitemapUrlOk(st)) {
            cmdOpt += "--sitemap-url " + quoteCommandArg(st) + " ";
        } else {
            cmdOpt += "--sitemap ";
        }
    }

    GetProfile("PauseFiles", st);
    st = st.trimmed();

    if (pauseRangeOk(st)) {
        cmdOpt += "--pause " + st + " ";
    }

    GetProfile("OtherHeaders", st);

    for (const QString &line : st.split('\n')) {
        const QString h = line.trimmed();

        if (oldBuilderValueOk(h, HTS_CDLMAXSIZE)) {
            cmdOpt += "-%X " + quoteCommandArg(h) + " ";
        }
    }

    GetProfile("DefaultReferer", st);

    if (oldBuilderValueOk(st, HTS_REFERER_MAXSIZE)) {
        cmdOpt += "-%R " + quoteCommandArg(st) + " ";
    }

    for (const char *kind : acceptRows()) {
        const QString v = engineTrimmed(GetProfile(acceptProfileKey(kind)).toString());

        if (oldBuilderValueOk(v, HTS_ACCEPT_MAXSIZE) && (kind != nullptr || !startsWithAcceptKind(v))) {
            cmdOpt += "--accept " + quoteCommandArg(kind != nullptr ? QLatin1String(kind) + "=" + v : v) + " ";
        }
    }

    GetProfile("MaxRetryAfter", st);
    st = st.trimmed();
    static const QRegularExpression seconds("^[0-9]+$");
    bool secondsOk = false;

    if (st.contains(seconds) && st.toInt(&secondsOk) <= HTS_MAX_RETRY_AFTER_LIMIT && secondsOk) {
        cmdOpt += "--max-retry-after " + st + " ";
    }

    GetProfile("StripQuery", st);

    if (oldBuilderValueOk(st, HTS_CDLMAXSIZE)) {
        cmdOpt += "--strip-query " + quoteCommandArg(st) + " ";
    }

    GetProfile("HostAlias", st);
    // Like the engine, drop the blanks around ',' and '=' so that each word is one rule.
    static const QRegularExpression aliasGlue("\\s*([,=])\\s*");
    static const QRegularExpression blanks("\\s+");

    for (const QString &rule : st.replace(aliasGlue, "\\1").split(blanks, Qt::SkipEmptyParts)) {
        if (oldBuilderValueOk(rule, HTS_URLMAXSIZE) && hts_host_alias_rule_ok(rule.toUtf8().constData())) {
            cmdOpt += "--host-alias " + quoteCommandArg(rule) + " ";
        }
    }

    if (oldBuilderValueOk(cookiesJar, 1024)) {
        cmdOpt += "--cookies-file " + quoteCommandArg(cookiesJar) + " ";
    }

#ifdef HTTRAQT_HAVE_BUNDLES

    if (oldBuilderValueOk(bundleDir, 1024)) {
        cmdOpt += "--bundle-dir " + quoteCommandArg(bundleDir) + " ";
    }

#endif

    GetProfile("LogType", n);

    if (n == 1) {
        cmdOpt += "-z ";
        GetProfile("DebugMode", n);

        if (n == 1) {
            cmdOpt += "-%H ";
        }
    } else if (n == 2) {
        cmdOpt += "-Z ";
        GetProfile("DebugMode", n);

        if (n == 1) {
            cmdOpt += "-%H ";
        }
    }

    GetProfile("HTTP10", n);

    if (n != 0) {
        cmdOpt += "-%h ";
    }

    GetProfile("TolerantRequests", n);

    if (n > 0) {
        cmdOpt += "-%B ";
    }

    GetProfile("UpdateHack", n);

    if (n > 0) {
        cmdOpt += "-%s ";
    }

    GetProfile("URLHack", n);

    if (n > 0) {
        cmdOpt += "-%u ";
    } else {
        cmdOpt += "-%u0 ";
    }

    if (choixdeb != 'g') {
        QString bld;

        GetProfile("Build", n);

        if (n == 14) {   // i.O.
            GetProfile("BuildString", st);
            bld = ("-N " + quoteCommandArg(st));
            //             cmdOpt += bld;
        } else {
            if (n >= 0 && n <= 5) {
                bld = "-N" + QString::number(n);
            } else if (n >= 6 && n <= 11) {
                bld = "-N10" + QString::number(n - 6);
            } else if (n == 12) {
                bld = "-N99";
            } else if (n == 13) {
                bld = "-N199";
            }
        }

        if (bld.length() > 0) {
            cmdOpt += (bld + " ");
        }
    }

    GetProfile("Dos", n);
    GetProfile("ISO9660", n1);

    if (n > 0) {
        cmdOpt += "-L0 ";
    } else if (n1 > 0) {
        cmdOpt += "-L2 ";
    }

    GetProfile("Index", n);

    if (n == 0) {
        cmdOpt += "-I0 ";
    }

    GetProfile("WordIndex", n);

    if (n == 0) {
        cmdOpt += "-%I0 ";
    } else {
        cmdOpt += "-%I ";
    }
    /*
        GetProfile("HTMLFirst", n);

        if (n == 1) {
            cmdOpt += "-p7 ";
        }
    */
    QString filter;
    GetProfile("PrimaryScan", n);      // filter

    if (n >= 0 && n <= 2) {
        filter = "-p" + QString::number(n) + " ";
    } else if (n == 3) {   /* default */
        GetProfile("HTMLFirst", n1);

        if (!n1) {
            filter = "-p3 ";
        }
    } else {
        if (n == 4) {
            filter = "-p7 ";
        }
    }


    GetProfile("Travel", n);

    if (n == 0) {
        filter += "-S ";
    } else if (n == 1) {
        filter += "-D ";
    } else if (n == 2) {
        filter += "-U ";
    } else if (n == 3) {
        filter += "-B ";
    }

    //
    GetProfile("GlobalTravel", n);

    if (n == 0) {
        filter += "-a ";
    } else if (n == 1) {
        filter += "-d ";
    } else if (n == 2) {
        filter += "-l ";
    } else if (n == 3) {
        filter += "-e ";
    }

    //
    GetProfile("RewriteLinks", n);

    if (n == 0) {
        filter += "-K0 ";
    } else if (n == 1) {
        filter += "-K ";
    } else if (n == 2) {
        filter += "-K3 ";
    } else if (n == 3) {
        filter += "-K4 ";
    }

    cmdOpt += filter;

    //sizemax
    GetProfile("MaxAll", nf);
    const qint64 maxAll = engineLimit(nf);

    if (maxAll > 0) {
        cmdOpt += ("-M" + QString::number(maxAll) + " ");
    }

    //pausebytes
    GetProfile("MaxWait", n);

    if (n > 0) {
        cmdOpt += ("-G" + QString::number(n) + " ");
    }

    GetProfile("MaxHtml", nf);
    const qint64 html = limitBytes(nf);
    GetProfile("MaxOther", nf);
    const qint64 other = limitBytes(nf);

    if (html >= 0 || other >= 0) {
        cmdOpt += ("-m" + QString::number(qMax(other, (qint64)0)) + "," + QString::number(qMax(html, (qint64)0)) + " ");
    }

    GetProfile("Sockets", n);

    if (n >= 0) {
        maxProgressRows = n;
    } else {
        maxProgressRows = 8;
    }

    cmdOpt += ("-c" + QString::number(maxProgressRows) + " ");

    GetProfile("TimeOut", n);

    if (n > 0) {
        cmdOpt += ("-T" + QString::number(n) + " ");
    }

    GetProfile("RateOut", n);

    if (n > 0) {
        cmdOpt += ("-J" + QString::number(n) + " ");
    }

    GetProfile("Retry", n);

    if (n > 0) {
        cmdOpt += ("-R" + QString::number(n) + " ");
    }

    int a = 0;
    GetProfile("RemoveTimeout", n);

    if (n > 0) {
        a += 1;
    }

    GetProfile("RemoveRateout", n);

    if (n > 0) {
        a += 2;
    }

    if (a > 0 ) {
        cmdOpt += ("-H" + QString::number(a) + " ");
    }

    GetProfile("KeepAlive", n);

    if (n > 0) {
        cmdOpt += "-%k ";
    } else {
        cmdOpt += "-%k0 ";
    }

    GetProfile("Log", n);

    if (n != 0) {
        cmdOpt += "-f2 ";
    } else {
        cmdOpt += "-Q ";
    }

    GetProfile("NoErrorPages", n);

    if (n > 0) {
        cmdOpt += "-o0 ";
    }

    //
    GetProfile("MaxTime", n);

    if (n > 0) {
        cmdOpt += ("-E" + QString::number(n) + " ");         // max timeout
    }

    GetProfile("MaxRate", nf);
    const qint64 maxRate = engineLimit(nf, INT_MAX);

    if (maxRate > 0) {
        cmdOpt += ("-A" + QString::number(maxRate) + " ");     // max rate
    }

    //     maxConnections = 0;

    GetProfile("MaxConn", n);

    if (n > 0) {
        cmdOpt += ("-%c" + QString::number(n) + " ");      // max connections
        //         maxConnections = n;
    }

    GetProfile("MaxLinks", n);

    if (n > 0) {
        cmdOpt += ("-#L" + QString::number(n) + " ");         // max links
    }

    GetProfile("UseHTTPProxyForFTP", n);

    if (n > 0) {
        cmdOpt += "-%f ";
    } else {
        cmdOpt += "-%f0 ";
    }

    //     cmdOpt += "#f";  // flush

    st = userAgent();

    if (st.length() > 0) {
        cmdOpt += (" -F " + quoteCommandArg(st) + " ");
    }

    GetProfile("Footer", st);

    if (st.length() > 0) {
        cmdOpt += (" -%F " + quoteCommandArg(st) + " ");
    }

    GetProfile("Proxy", st);

    if (st.length() > 0) {
        GetProfile("ProxyType", n);
        st = proxyScheme(n) + (st.startsWith('-') ? "%2D" + st.mid(1) : st); // else read as an option
        GetProfile("Port", n);
        st += ":" + QString::number(n);

        if (oldBuilderValueOk(st, HTS_CDLMAXSIZE)) {
            cmdOpt += (" -P " + quoteCommandArg(st) + " ");
        }
    }

    GetProfile("AcceptLanguage", st);
    st = st.trimmed();

    if (st.isEmpty()) {
        st = uiAcceptLanguage();
    }

    if (oldBuilderValueOk(st, HTS_LANGISO_MAXSIZE)) {
        cmdOpt += " -%l " + quoteCommandArg(st) + " ";
    }

    if (choixdeb == '!') {
        cmdOpt += " --testlinks ";
    } else if (choixdeb == 'Y') {
        cmdOpt += " --mirrorlinks ";
    }

    if (currentProject.length() > 0) {
        cmdOpt += " -O " + quoteCommandArg(currentWorkDir + "/" + currentProject + "/") + " ";
    }

    GetProfile("WildCardFilters", st);

    if (st.length() > 0) {
        cmdOpt += (" " + st);
    }

    for (int an = 1; an < 9; an++) {
        QString st1, st2;
        QString n1, n2;
        n1 = "MIMEDefsMime" + QString::number(an);
        n2 = "MIMEDefsExt" + QString::number(an);
        GetProfile(n1, st1);
        GetProfile(n2, st2);

        if (st1.length() > 0 && st2.length() > 0) {
            cmdOpt += (" --assume " + st2 + "=" + st1 + " ");
        }
    }

    return cmdOpt;
}
#endif


void cOptions::initOptions()
{
    //     QMap<QString, OptStruct> m;
    prOptions[ "Near" ] = 1;
    prOptions[ "ParseAll" ] = 1;
    prOptions[ "Test" ] = 0;
    prOptions[ "HTMLFirst" ] = 0;
    prOptions[ "Dos" ] = 0;
    prOptions[ "ISO9660" ] = 0;
    prOptions[ "NoErrorPages" ] = 0;
    prOptions[ "NoExternalPages" ] = 1;
    prOptions[ "NoPwdInPages" ] = 0;
    prOptions[ "NoQueryStrings" ] = 0;
    prOptions[ "NoPurgeOldFiles" ] = 0;
    prOptions[ "Build" ] = 0;
    prOptions[ "WildCardFilters" ] = "+*.png +*.gif +*.jpg +*.css +*.js -ad.doubleclick.net/*";
    prOptions[ "Depth" ] = -1;
    prOptions[ "ExtDepth" ] = 0;
    prOptions[ "CurrentAction" ] = 0;
    // Limits are in MB, stored as doubles so that byte counts round-trip.
    prOptions[ "MaxHtml" ] = -1.0;
    prOptions[ "MaxOther" ] = -1.0;
    prOptions[ "MaxAll" ] = -1.0;
    prOptions[ "MaxWait" ] = 0;
    prOptions[ "MaxTime" ] = -1;
    prOptions[ "MaxRate" ] = -1.0;
    prOptions[ "MaxConn" ] = -1;
    prOptions[ "MaxLinks" ] = -1;
    prOptions[ "Proxy" ] = "";
    prOptions[ "ProxyType" ] = 0;
    prOptions[ "CurrentUrl" ] = "";
    prOptions[ "CurrentURLList" ] = "";
    prOptions[ "Category" ] = "";
    prOptions[ "BuildString" ] = "%h%p/%n%q.%t";
    prOptions[ "UseHTTPProxyForFTP" ] = 1;
    prOptions[ "PrimaryScan" ] = 4;
    prOptions[ "DebugMode" ] = 0;
    prOptions[ "UserID" ] = "Mozilla/5.0 (X11; U; Linux i686; I; rv:17.0.1) Gecko/20100101 Firefox/17.0.1";
    prOptions[ "BrowserName" ] = "Firefox";
    prOptions[ "BrowserID" ] = "Mozilla/5.0 (%s; rv:17.0.1) Gecko/20100101 Firefox/17.0.1";
    prOptions[ "osID" ] = "X11; U; Linux i686; I";
    prOptions[ "Travel" ] = 1;
    prOptions[ "GlobalTravel" ] = 0;
    prOptions[ "RewriteLinks" ] = 0;
    prOptions[ "Footer" ] = "<!-- Mirrored from %s%s by HTTraQt Website Copier/1.x [Karbofos 2012-2023] %s -->";
    prOptions[ "Cache" ] = 1;
    prOptions[ "TimeOut" ] = -1;
    prOptions[ "Sockets" ] = 8;
    prOptions[ "Retry" ] = -1;
    prOptions[ "KeepAlive" ] = 1;
    prOptions[ "RemoveTimeout" ] = 0;
    prOptions[ "RemoveRateout" ] = 0;
    prOptions[ "RateOut" ] = 0;
    prOptions[ "StoreAllInCache" ] = 0;
    prOptions[ "Warc" ] = 0;
    prOptions[ "WarcFile" ] = "";
    prOptions[ "WarcCdx" ] = 0;
    prOptions[ "CheckCert" ] = 0;
    prOptions[ "BrowserHeaders" ] = 1;
    prOptions[ "Utf8Conversion" ] = 1;
    prOptions[ "NoCompression" ] = 0;
    prOptions[ "FromEmail" ] = "";
    prOptions[ "BindAddress" ] = "";
    prOptions[ "IPVersion" ] = 0;
    prOptions[ "Mptcp" ] = 0;
    prOptions[ "SingleFile" ] = 0;
    prOptions[ "SingleFileMaxSize" ] = "";
    prOptions[ "Sitemap" ] = 0;
    prOptions[ "SitemapUrl" ] = "";
    prOptions[ "PauseFiles" ] = "";
    prOptions[ "KeepWww" ] = 0;
    prOptions[ "KeepSlashes" ] = 0;
    prOptions[ "KeepQueryOrder" ] = 0;
    prOptions[ "MailIndex" ] = 0;
    prOptions[ "Changes" ] = 0;
    prOptions[ "OtherHeaders" ] = "";
    prOptions[ "AcceptLanguage" ] = "";
    prOptions[ "DefaultReferer" ] = "";
    for (const char *kind : acceptRows()) {
        prOptions[ acceptProfileKey(kind) ] = "";
    }

    prOptions[ "MaxRetryAfter" ] = "";
    prOptions[ "StripQuery" ] = "";
    prOptions[ "HostAlias" ] = "";
    prOptions[ "CookiesFile" ] = "";
    prOptions[ "Wacz" ] = 0;

    for (int j = 1; j <= 8; ++j) {
        QString n;
        n = "MIMEDefsMime" + QString::number(j);
        prOptions[ n ] = "";
        n = "MIMEDefsExt" + QString::number(j);
        prOptions[ n ] = "";
    }

    prOptions[ "NoRecatch" ] = 0;
    prOptions[ "Log" ] = 0;
    prOptions[ "Index" ] = 1;
    prOptions[ "BuildTopIndex" ] = 1;
    prOptions[ "WordIndex" ] = 0;
    prOptions[ "LogType" ] = 0;
    prOptions[ "URLHack" ] = 1;
    prOptions[ "Cookies" ] = 1;
    prOptions[ "UpdateHack" ] = 1;
    prOptions[ "ParseJava" ] = 1;
    prOptions[ "TolerantRequests" ] = 0;
    prOptions[ "HTTP10" ] = 0;
    prOptions[ "CheckType" ] = 1;
    prOptions[ "FollowRobotsTxt" ] = 2;
    prOptions[ "Port" ] = 21;
}




