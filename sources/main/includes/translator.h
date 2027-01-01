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

#ifndef LANGUAGE_HEADER
#define LANGUAGE_HEADER

#include <QString>
#include <QVector>
// #include <QStringList>

class cTranslator
{
    public:
        /// Loads a language from the engine's catalog @p engineFile.
        /// Returns false when the file holds no pair, which leaves English.
        bool loadTranslation(const QString &engineFile);
    public:
        static const QString translate(int id);
        /// Returns the text for @p id split into its lines, for a combo box.
        static QStringList translatedList(int id);
        /// Returns @p text without its trailing dots, "…" or spaces.
        static QString withoutEllipsis(QString text);
        /// Returns @p text ending with one "…", whatever dots it ended with.
        static QString withEllipsis(const QString &text);
        /// Returns the English text of the catalog text shown as @p shown, or a null string when no text shows so.
        static QString englishOf(const QString &shown);
        static QString engText[];
    private:
        static QVector<QString> translateTable;
};


enum TR_CONSTS {
#define X(id, text) id,
#include "translator_texts.h"
#undef X
    _ENG_TEXT_END // the empty end marker
};


#endif
