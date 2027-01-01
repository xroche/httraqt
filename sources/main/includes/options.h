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

#ifndef OPTIONS_HEADER
#define OPTIONS_HEADER


#include "htinterface.h"
// #include "htsstrings.h"

#ifdef __cplusplus
extern "C"
{
#endif

#include <httrack-library.h>
#include <htsglobal.h>
#include <htswrap.h>
#include <htsstrings.h>
#include <htsopt.h>
#include <htsdefines.h>


#ifdef __cplusplus
}
#endif

#include "liveedit.h"

#include <QWidget>
#include <QString>
#include <QVariant>
#include <QMap>
#include <QSettings>
#include <QStringList>
#include <QByteArray>
#include <QList>
#include <QPair>
#include <QVector>


/// How a profile value is kept in prOptions and written to winprofile.ini.
enum class OptionType {
    Int,
    LongLong,  // MaxWait, a byte count the engine reads as 64 bits
    Megabytes, // a size limit, kept in MB as a double so byte counts round-trip
    Rate,      // MaxConn, connections per second
    Text,
};

/// Flags of an OptionSpec.
enum OptionFlag {
    NoFlags = 0,
    ZeroIsUnset = 1, // HTTraQt 1.4 saved this limit unset as 0
    ProjectOnly = 2, // the global defaults leave it out
    NotSaved = 4,    // saved inside another key: ISO9660 is bit 1 of Dos
    Trimmed = 8,     // saved without surrounding blanks
};

/// One profile key, its type, the value a new project gets (-1 leaves the engine default) and its OptionFlag bits.
struct OptionSpec {
    QString key;
    OptionType type;
    QVariant def;
    int flags;
};

/// Returns every profile key with its type, default and flags.
const QVector<OptionSpec> &optionSpecs();

/// Returns the spec of @p key, or nullptr for a key the profile does not have.
const OptionSpec *optionSpec(const QString &key);

class cOptions
{
    public:
        void initOptions();
        /// Returns the value initOptions() gives @p key, or an invalid QVariant for an unknown key.
        static QVariant defaultOption(const QString &key);
        void loadOptions(QSettings *s);
        void saveOptions(QSettings *s, bool gl);

        void SetProfile(const QString &variName, double val);
        void SetProfile(const QString &variName, int val);
        void SetProfile(const QString &variName, const QString &val);

        void SetProfile(const QString &variName, const QVariant &val);

        // Sets val to 0 (int) or -1 (no limit) when the value is missing or not a number.
        void GetProfile(const QString &variName, int &val);
        void GetProfile(const QString &variName, double &val);
        void GetProfile(const QString &variName, QString &val);

        QVariant GetProfile(const QString &variName);

        /// Escapes a winprofile.ini value as WinHTTrack, WebHTTrack and Android all do.
        static void profile_code(QString &from);
        /// Reverses profile_code(), passing any other %xx through.
        static void profile_decode(QString &from);
        /// Returns the profile as winprofile.ini text for hts_winprofile_argv(), without the URLs.
        QByteArray profileText();

        /// Returns the engine command line for the action index @p num, or "" without a URL.
        QString cmdArgumentsOptions(int num);
        /// Returns the engine arguments for the Action combo index @p num, and sets maxProgressRows.
        /// Returns none without a URL, or if the engine cannot read the profile.
        QStringList engineArguments(int num);
        /// Is the user-defined structure picked, but refused by hts_winprofile_argv()?
        bool userStructureDropped();
        /// Returns the scan-rule words and HostAlias rules the engine drops from profileText().
        QStringList droppedProfileWords();
        /// The Build combo's last row, which the engine reads as the user-defined structure.
        static constexpr int userStructureRow = 14;
        /// Returns the Accept-Language sent when the profile has none: the UI language, then English, then "*".
        QString uiAcceptLanguage() const;
        /// Applies the live options to @p opt. Returns those that did not apply as asked.
        LiveReport applyLiveOptions(httrackp *opt);
        /// Returns the profile's live options as hts_set_live_option() arguments.
        QStringList liveOptionArgs();
        /// Returns the profile keys liveOptionArgs() reads, so the options a running mirror takes.
        QStringList liveOptionKeys();
        /// Returns the open project's folder, or "" when no project is open.
        QString currentProjectDir() const;

    public:
        static QMap<QString, QVariant> prOptions;
        int maxProgressRows;
        QString selectedLang;
        /// The project's copy of the cookies file for the next mirror, or empty.
        QString cookiesJar;
        /// The project folder when it holds a login bundle, or empty. The engine reads bundles from -O.
        QString bundleDir;
        QString currentProject;
        QString currentWorkDir;
        QString currentAppDir;
        /// Which live options does the mirror have? In liveOptionArgs() form.
        QStringList liveApplied;

    private:
        /// Returns BrowserID with %s replaced by osID, on one line.
        QString userAgent();
        /// Returns the encoded winprofile.ini entries. @p gl leaves out the URLs.
        QList<QPair<QString, QString> > profileEntries(bool gl);
        /// Collects the keys GetProfile() reads while it is set.
        QStringList *profileReads = nullptr;
};



#endif
