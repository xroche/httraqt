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
#include <iterator>


#include "includes/catalogs.h"
#include "includes/translator.h"
#include "includes/httraqt.h"

extern HTTraQt* mainWidget;

QVector<QString> cTranslator::translateTable;


QString cTranslator::engText[] = {
#define X(id, text) text,
#include "includes/translator_texts.h"
#undef X
    ""
};

static constexpr const char *idNames[] = {
#define X(id, text) #id,
#include "includes/translator_texts.h"
#undef X
};

static constexpr bool byteLess(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return static_cast<unsigned char>(*a) < static_cast<unsigned char>(*b);
}

static constexpr bool idsSorted()
{
    for (std::size_t i = 1; i < std::size(idNames); i++) {
        if (!byteLess(idNames[i - 1], idNames[i])) {
            return false;
        }
    }

    return true;
}
static_assert(idsSorted(), "sort translator_texts.h by id, in byte order (LC_ALL=C sort)");



bool cTranslator::loadTranslation(const QString &engineFile)
{
    const int vecSize = static_cast<int>(std::size(engText));
    translateTable.clear();
    translateTable.resize(vecSize);
    const QHash<QString, QString> pairs = readEnginePairs(engineFile);

    for (int i = 0; i < vecSize; i++) {
        QString eng = engText[i];
        eng.replace("%HOME%", QDir::homePath());
        translateTable[i] = pairs.value(eng);
    }

    return !pairs.isEmpty();
}


QStringList cTranslator::translatedList(int id)
{
    return translate(id).split("\n");
}


QString cTranslator::withoutEllipsis(QString text)
{
    text = text.trimmed();

    while (text.endsWith('.') || text.endsWith(QChar(0x2026))) {
        text.chop(1);
    }

    return text.trimmed();
}


QString cTranslator::withEllipsis(const QString &text)
{
    return withoutEllipsis(text) + QChar(0x2026);
}


// Returns @p text without its trailing colon, dots, "…" or spaces.
static QString bareText(QString text)
{
    text = cTranslator::withoutEllipsis(text);

    while (text.endsWith(':') || text.endsWith(QChar(0xFF1A))) {
        text = cTranslator::withoutEllipsis(text.chopped(1));
    }

    return text;
}


QString cTranslator::englishOf(const QString &shown)
{
    const QString bare = bareText(shown);

    for (int id = 0; id < _ENG_TEXT_END; id++) {
        const QString text = translate(id).section('\t', 0, 0);

        if (text == shown || bareText(text) == bare) {
            return QString(engText[id]).replace("%HOME%", QDir::homePath());
        }
    }

    return QString();
}


const QString cTranslator::translate( int id )
{
    QString m;

    if (id < 0 || id >= static_cast<int>(std::size(engText))) {
        return "";
    }

    if (translateTable.size() == 0) {
        return QString(engText[id]);
    }

    if (translateTable[id].length() == 0) {
        m = QString(engText[id]);
    } else {
        m = translateTable[id];
    }

    if (m.indexOf("%HOME%") >= 0) {
        m.replace("%HOME%", QDir::homePath());
    }

    return m;
}




