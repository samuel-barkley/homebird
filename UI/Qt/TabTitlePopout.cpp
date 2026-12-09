/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/StdLibExtras.h>
#include <UI/Qt/ChromeStyle.h>
#include <UI/Qt/TabTitlePopout.h>
#include <UI/Qt/Theme.h>

#include <cmath>

#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QTimer>

namespace Ladybird {

// The room around the title, and the most that the title's room is allowed to be.
static constexpr int TITLE_LEADING_PADDING = 6;
static constexpr int TITLE_TRAILING_PADDING = 12;
static constexpr int MAX_WIDTH = 320;
// A title too long for its room fades out over this width, as it does on a tab.
static constexpr int TITLE_FADE_WIDTH = 24;
static constexpr int HIDE_DELAY_MS = 60;

TabTitlePopout::TabTitlePopout(QWidget& parent)
    : QWidget(&parent)
{
    setObjectName("LadybirdTabTitlePopout");
    // OPTIMIZATION: A native child that Qt creates as it is shown stacks above whatever presents the page, so the page
    //               doesn't have to step aside, and be painted by Qt, each time a title comes and goes.
    setAttribute(Qt::WA_DontCreateNativeAncestors);
    setAttribute(Qt::WA_NativeWindow);
    // NB: The title is not a control. A pointer over it is still over the tab that it grew out of, or over the page.
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    hide();

    m_hide_timer = new QTimer(this);
    m_hide_timer->setSingleShot(true);
    m_hide_timer->setInterval(HIDE_DELAY_MS);
    connect(m_hide_timer, &QTimer::timeout, this, &TabTitlePopout::hide_now);
}

void TabTitlePopout::show_for(QString const& title, QRect const& card, bool selected)
{
    m_hide_timer->stop();
    if (title.isEmpty()) {
        hide_now();
        return;
    }

    m_title = title;
    m_selected = selected;

    QFontMetricsF metrics(ChromeStyle::chrome_title_font());
    auto text_width = static_cast<int>(std::ceil(metrics.horizontalAdvance(m_title)));
    auto width = min(TITLE_LEADING_PADDING + text_width + TITLE_TRAILING_PADDING, MAX_WIDTH);
    // NB: The title starts where the tab's card ends and stays within the window.
    width = min(width, max(0, parentWidget()->width() - card.right() - 1));
    if (width <= 0) {
        hide_now();
        return;
    }

    QRect new_geometry(card.right() + 1, card.top(), width, card.height());
    auto uncovers_page = isVisible() && !new_geometry.contains(geometry());
    setGeometry(new_geometry);
    if (isHidden()) {
        show();
        raise();
    }
    update();
    if (uncovers_page && on_page_uncovered)
        on_page_uncovered();
}

void TabTitlePopout::hide_soon()
{
    if (isVisible())
        m_hide_timer->start();
}

void TabTitlePopout::hide_now()
{
    m_hide_timer->stop();
    auto was_visible = isVisible();
    hide();
    if (was_visible && on_page_uncovered)
        on_page_uncovered();
}

void TabTitlePopout::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    auto const& chrome = Theme::chrome(*this);

    // NB: A native surface is opaque, so the hover fill that a tab has over the rail is laid over the rail's own color.
    QColor fill = chrome.toolbar;
    if (!m_selected) {
        auto hover = chrome.hover;
        auto base = chrome.sidebar;
        auto alpha = hover.alphaF();
        fill = QColor::fromRgbF(
            hover.redF() * alpha + base.redF() * (1 - alpha),
            hover.greenF() * alpha + base.greenF() * (1 - alpha),
            hover.blueF() * alpha + base.blueF() * (1 - alpha));
    }
    painter.fillRect(rect(), fill);
    // NB: The edge toward the page is square, as a native surface can't show the page through a rounded one.
    painter.fillRect(0, 0, width(), 1, chrome.divider);
    painter.fillRect(0, height() - 1, width(), 1, chrome.divider);
    painter.fillRect(width() - 1, 0, 1, height(), chrome.divider);

    auto font = ChromeStyle::chrome_title_font();
    QFontMetricsF metrics(font);
    auto text_width = metrics.horizontalAdvance(m_title);

    // A title that does not fit is faded out at its end, rather than cut short with an ellipsis.
    QPixmap text_layer(size() * devicePixelRatio());
    text_layer.setDevicePixelRatio(devicePixelRatio());
    text_layer.fill(Qt::transparent);
    {
        QPainter text_painter(&text_layer);
        text_painter.setFont(font);
        text_painter.setPen(Theme::chrome(*this).text);
        auto baseline = (height() - metrics.height()) / 2.0 + metrics.ascent();
        text_painter.drawText(QPointF(TITLE_LEADING_PADDING, baseline), m_title);
        if (TITLE_LEADING_PADDING + text_width > width() - TITLE_TRAILING_PADDING) {
            QLinearGradient fade(width() - TITLE_FADE_WIDTH - 1, 0, width() - 1, 0);
            fade.setColorAt(0.0, Qt::black);
            fade.setColorAt(1.0, Qt::transparent);
            text_painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
            text_painter.fillRect(QRectF(width() - TITLE_FADE_WIDTH - 1, 0, TITLE_FADE_WIDTH, height()), fade);
        }
    }
    painter.drawPixmap(0, 0, text_layer);
}

}
