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

// Returns the first colour from @p from toward @p to with 4.5:1 on both @p back1 and @p back2, or @p to.
static QColor firstReadable(const QColor &from, const QColor &to, const QColor &back1, const QColor &back2)
{
    for (int step = 0; step <= 255; step++) {
        auto mix = [step](int a, int b) {
            return a + (b - a) * step / 255;
        };
        const QColor c(mix(from.red(), to.red()), mix(from.green(), to.green()), mix(from.blue(), to.blue()));

        if (contrastRatio(c, back1) >= 4.5 && contrastRatio(c, back2) >= 4.5) {
            return c;
        }
    }

    return to;
}


QColor readablePlaceholder(const QColor &text, const QColor &base)
{
    return firstReadable(base, text, base, base);
}


QColor readableLink(const QColor &link, const QColor &text, const QColor &window, const QColor &base)
{
    return firstReadable(link, text, window, base);
}


// Sets readable placeholder and link colours in the active and inactive groups. Disabled text is exempt from contrast.
static void applyReadableColours()
{
    QPalette pal = QApplication::palette();
    bool changed = false;

    for (const QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive}) {
        const QColor text = pal.color(group, QPalette::Text);
        const QColor base = pal.color(group, QPalette::Base);
        const QColor window = pal.color(group, QPalette::Window);
        const struct {
            QPalette::ColorRole role;
            QColor want;
        } roles[] = {
            {QPalette::PlaceholderText, readablePlaceholder(text, base)},
            {QPalette::Link, readableLink(pal.color(group, QPalette::Link), text, window, base)},
            {QPalette::LinkVisited, readableLink(pal.color(group, QPalette::LinkVisited), text, window, base)},
        };

        for (const auto &r : roles) {
            if (pal.color(group, r.role) != r.want) {
                pal.setColor(group, r.role, r.want);
                changed = true;
            }
        }
    }

    // setPalette() comes back here through ApplicationPaletteChange, and then finds nothing to change.
    if (changed) {
        QApplication::setPalette(pal);
    }
}

// Hides the tooltip at once. QToolTip::hideText() leaves it up 300 ms, and a quick second Escape would be eaten too.
static void hideTipNow()
{
    for (QWidget *w : QApplication::topLevelWidgets()) {
        if (w->inherits("QTipLabel")) {
            w->hide();
        }
    }
}

class ReadableHelp : public QObject
{
    public:
        ReadableHelp() : QObject(qApp) {}

    protected:
        bool eventFilter(QObject *obj, QEvent *event) override;

    private:
        bool swallowEscapePress = false; ///< an Escape override only hid a tooltip, so its key press goes nowhere
};

void installReadableHelp()
{
    qApp->installEventFilter(new ReadableHelp);
    applyReadableColours();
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
            swallowEscapePress = static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape && QToolTip::isVisible();

            if (swallowEscapePress) {
                hideTipNow();
                event->accept();
                return true;
            }

            break;

        case QEvent::KeyPress:
            if (swallowEscapePress) {
                swallowEscapePress = false;
                return true;
            }

            break;

        case QEvent::ApplicationPaletteChange:
            if (obj == qApp) {
                applyReadableColours();
            }

            break;

        default:
            break;
    }

    return QObject::eventFilter(obj, event);
}
