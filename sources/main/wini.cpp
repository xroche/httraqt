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

#include "includes/wini.h"

// WinHTTrack writes cp1252 in the West unless the file says Charset=UTF-8, so we always write UTF-8 with that line.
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

static bool isCharsetKey(const QString &key)
{
    return key.trimmed().compare("Charset", Qt::CaseInsensitive) == 0;
}

bool writeWIniFile(QIODevice &device, const QSettings::SettingsMap &map)
{
    if ( device.isOpen () && ! map.empty() ) {
        QSettings::SettingsMap utf8Map;

        for (QSettings::SettingsMap::const_iterator it = map.begin(); it != map.end(); ++it) {
            if (!isCharsetKey(it.key())) {
                utf8Map.insert(it.key(), it.value());
            }
        }

        utf8Map.insert("Charset", "UTF-8");
        QByteArray out;

        for (QSettings::SettingsMap::const_iterator it = utf8Map.constBegin(); it != utf8Map.constEnd(); ++it) {
            out += QString ( "%1=%2\n" ).arg ( it.key(), it.value().toString() ).toUtf8();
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
        bool allUtf8 = true;
        bool sawCharset = false;
        bool declaredUtf8 = false;

        // A UTF-8 BOM would hide a Charset key on the first line.
        if (device.peek(3) == "\xEF\xBB\xBF") {
            device.read(3);
        }

        while ( ! device.atEnd() ) {
            QByteArray line = device.readLine().trimmed();

            if ( line.startsWith ( "#" )) {
                continue;
            }

            if ( !line.contains ( "=" )) {
                continue;
            }

            const int pos = line.indexOf("=");

            // The first Charset key wins, as in WinHTTrack.
            if (!sawCharset && isCharsetKey(QString::fromLatin1(line.left(pos)))) {
                const QByteArray charset = line.mid(pos + 1).trimmed();
                sawCharset = true;
                declaredUtf8 = charset.compare("UTF-8", Qt::CaseInsensitive) == 0 || charset.compare("utf8", Qt::CaseInsensitive) == 0;
            }

            allUtf8 = allUtf8 && line.isValidUtf8();
            lines << line;
        }

        for (const QByteArray &line : lines) {
            // A declared file decodes per line, so one stray cp1252 byte does not spoil the other lines.
            const bool asUtf8 = declaredUtf8 ? line.isValidUtf8() : allUtf8;
            const QString text = asUtf8 ? QString::fromUtf8(line) : fromCp1252(line);
            const int pos = text.indexOf("=");
            const QString key = text.left(pos);

            if ( ! key.isEmpty() ) {
                // Text keeps leading zeros, and loadOptions() converts by the option's type.
                map.insert ( key, text.mid(pos + 1) );
            }
        }

        return true;
    }

    return false;
}
