// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Xavier Roche

#include <cmath>
#include <QApplication>
#include <QKeyEvent>
#include <QPalette>
#include <QToolTip>
#include <QWidget>
#include "includes/readablehelp.h"

static double luminance(const QColor &c)
{
    auto channel = [](double v) {
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
}

double contrastRatio(const QColor &a, const QColor &b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

QColor readablePlaceholder(const QColor &text, const QColor &base)
{
    for (int step = 0; step <= 255; step++) {
        auto mix = [step](int from, int to) {
            return from + (to - from) * step / 255;
        };
        const QColor c(mix(base.red(), text.red()), mix(base.green(), text.green()), mix(base.blue(), text.blue()));

        if (contrastRatio(c, base) >= 4.5) {
            return c;
        }
    }

    return text;
}

// Sets the placeholder colour of the active and inactive groups. Disabled text is exempt from contrast.
static void applyPlaceholder()
{
    QPalette pal = QApplication::palette();
    bool changed = false;

    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        const QColor want = readablePlaceholder(pal.color(group, QPalette::Text), pal.color(group, QPalette::Base));

        if (pal.color(group, QPalette::PlaceholderText) != want) {
            pal.setColor(group, QPalette::PlaceholderText, want);
            changed = true;
        }
    }

    // Unchanged on the second pass, so the palette change this sends ends here.
    if (changed) {
        QApplication::setPalette(pal);
    }
}

ReadableHelp::ReadableHelp() : QObject(qApp)
{
    qApp->installEventFilter(this);
    applyPlaceholder();
}

bool ReadableHelp::eventFilter(QObject *obj, QEvent *event)
{
    switch (event->type()) {
        case QEvent::ToolTip:
            // A day, rather than Qt's 10 seconds. Leaving the control still hides it.
            if (obj->isWidgetType() && static_cast<QWidget *>(obj)->toolTipDuration() < 0) {
                static_cast<QWidget *>(obj)->setToolTipDuration(24 * 3600 * 1000);
            }

            break;

        // The override comes before any shortcut and before the tooltip's own filter hides it on the key press.
        case QEvent::ShortcutOverride:
            if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape && (eatEscape || QToolTip::isVisible())) {
                QToolTip::hideText();
                eatEscape = true;
                event->accept();
                return true;
            }

            break;

        case QEvent::KeyPress:
            if (eatEscape) {
                eatEscape = false;
                return static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape;
            }

            break;

        case QEvent::ApplicationPaletteChange:
            if (obj == qApp) {
                applyPlaceholder();
            }

            break;

        default:
            break;
    }

    return QObject::eventFilter(obj, event);
}
