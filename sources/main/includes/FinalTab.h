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

#ifndef FINWIDGET_H
#define FINWIDGET_H

#include <optional>
#include <QWidget>

#include "httraqt.h"
#include "mirrorend.h"
#include "ui_FinalTab.h"


class HTTraQt;

class FinalTab: public QWidget, public Ui::FinalTab, public cTranslator
{
        Q_OBJECT
    public:
        FinalTab(QWidget *parent = 0, Qt::WindowFlags fl = Qt::WindowType::Widget);
    public slots:
        void translateTab(void);
        void showEndState(MirrorEnd end, const QString &message = QString(), const QString &reason = QString());
    public:
        /// How did the last mirror end? Unset until one ends.
        std::optional<MirrorEnd> lastEnd() const
        {
            return endState;
        }

    protected:
        void resizeEvent(QResizeEvent *event) override;
        void showEvent(QShowEvent *event) override;
        void hideEvent(QHideEvent *event) override;

    private slots:
        void onBrowseLocalWebsite();
        void onViewLog();
        void onBlink();

    private:
        /// Names the log button after the mirror's errors, and blinks it while the page shows them.
        void updateLogButton();
        /// Shows or hides the log button's text, keeping its size and shortcut.
        void showLogText(bool shown);
        QTimer *logBlink;
        bool logTextShown = true;
        QSize logMinSize; ///< the minimum size the form gives the log button
        /// Did the mirror shown on this page log any error?
        bool hadErrors() const;
        HTTraQt* parent;
        std::optional<MirrorEnd> endState; ///< unset until a mirror ends
        QString endMessage; ///< the engine's message for a failed mirror
        QString endReason; ///< the engine's reason name for a failed or rolled-back mirror
        EngineLog::FailedSummary failedLinks; ///< the links that failed during the mirror shown
};

#endif
