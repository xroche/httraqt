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

#include <QIODevice>
#include <QStringDecoder>

#include "includes/wini.h"

// WinHTTrack writes its ANSI codepage, cp1252 in the West, unless the file says Charset=UTF-8. Bytes 0x80 to 0x9F:
static const char16_t cp1252High[32] = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178
};

static QString fromCp1252(const QByteArray &bytes)
{
    QString text;
    text.reserve(bytes.size());

    for (const char c : bytes) {
        const uchar b = uchar(c);
        text += (b >= 0x80 && b < 0xA0) ? QChar(cp1252High[b - 0x80]) : QChar(b);
    }

    return text;
}

// Appends TEXT to OUT in cp1252, or returns false when cp1252 lacks one of its characters.
static bool appendCp1252(QByteArray &out, const QString &text)
{
    for (const QChar ch : text) {
        const char16_t u = ch.unicode();
        int b = (u < 0x80 || (u >= 0xA0 && u <= 0xFF)) ? u : -1;

        for (int i = 0; b < 0 && i < 32; i++) {
            if (cp1252High[i] == u) {
                b = 0x80 + i;
            }
        }

        if (b < 0) {
            return false;
        }

        out += char(b);
    }

    return true;
}

static bool isUtf8(const QByteArray &bytes)
{
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString text = utf8(bytes);
    return !utf8.hasError();
}

// The Charset key, matched case-blind as WinHTTrack does.
static QSettings::SettingsMap::const_iterator findCharset(const QSettings::SettingsMap &map)
{
    for (QSettings::SettingsMap::const_iterator it = map.begin(); it != map.end(); ++it) {
        if (it.key().compare("Charset", Qt::CaseInsensitive) == 0) {
            return it;
        }
    }

    return map.end();
}

static bool declaresUtf8(const QSettings::SettingsMap &map)
{
    const QSettings::SettingsMap::const_iterator it = findCharset(map);
    return it != map.end() && (it.value().toString().compare("UTF-8", Qt::CaseInsensitive) == 0
                               || it.value().toString().compare("utf8", Qt::CaseInsensitive) == 0);
}

static QString iniLine(QSettings::SettingsMap::const_iterator it)
{
    return QString ( "%1=%2\n" ).arg ( it.key(), it.value().toString() );
}

bool writeWIniFile(QIODevice &device, const QSettings::SettingsMap &map)
{
    if ( device.isOpen () && ! map.empty() ) {
        QByteArray out;
        bool fits = !declaresUtf8(map);

        for (QSettings::SettingsMap::const_iterator it = map.begin(); fits && it != map.end(); ++it) {
            fits = appendCp1252(out, iniLine(it));
        }

        if (!fits) {
            // A character cp1252 lacks moves the whole file to UTF-8, declared so that WinHTTrack reads it.
            QSettings::SettingsMap utf8 = map;

            while (!declaresUtf8(utf8) && findCharset(utf8) != utf8.constEnd()) {
                utf8.remove(findCharset(utf8).key());
            }

            if (!declaresUtf8(utf8)) {
                utf8.insert("Charset", "UTF-8");
            }

            out.clear();

            for (QSettings::SettingsMap::const_iterator it = utf8.constBegin(); it != utf8.constEnd(); ++it) {
                out += iniLine(it).toUtf8();
            }
        }

        return device.write(out) == out.size();
    }

    return false;
}


bool readWIniFile(QIODevice &device, QSettings::SettingsMap &map)
{
    if ( device.isOpen () ) {
        if ( !map.empty() ) {
            map.clear();
        }

        QList<QByteArray> lines;
        bool utf8 = true;
        bool ascii = true;

        while ( ! device.atEnd() ) {
            QByteArray line = device.readLine().trimmed();

            if ( line.startsWith ( "#" )) {
                continue;
            }

            if ( !line.contains ( "=" )) {
                continue;
            }

            utf8 = utf8 && isUtf8(line);

            for (const char c : line) {
                ascii = ascii && uchar(c) < 0x80;
            }

            lines << line;
        }

        for (const QByteArray &line : lines) {
            int pos = line.indexOf("=");
            QString key = utf8 ? QString::fromUtf8(line.left(pos)) : fromCp1252(line.left(pos));
            QString val = utf8 ? QString::fromUtf8(line.mid(pos + 1)) : fromCp1252(line.mid(pos + 1));

            if ( ! key.isEmpty() ) {
                // Text keeps leading zeros, and loadOptions() converts by the option's type.
                map.insert ( key, val );
            }
        }

        // Old HTTraQt wrote UTF-8 without the key, so declare it, or the next save would write cp1252.
        if (utf8 && !ascii && findCharset(map) == map.end()) {
            map.insert("Charset", "UTF-8");
        }

        return true;
    }

    return false;
}
