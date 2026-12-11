/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <UI/Qt/CaptureBadge.h>
#include <UI/Qt/Icon.h>
#include <UI/Qt/Theme.h>

#include <QPainter>

namespace Ladybird {

static constexpr int ICON_SIZE = 16;
static constexpr int ICON_GAP = 8;
static constexpr int PADDING = 8;
static constexpr int WINDOW_MARGIN = 8;

CaptureBadge::CaptureBadge(QWidget& parent)
    : QWidget(&parent)
{
    setObjectName("LadybirdCaptureBadge");
    // OPTIMIZATION: A native child that Qt creates as it is shown stacks above whatever presents the page, so the page
    //               doesn't have to step aside, and be painted by Qt, for the badge.
    setAttribute(Qt::WA_DontCreateNativeAncestors);
    setAttribute(Qt::WA_NativeWindow);
    // NB: The badge is not a control. The page under it still gets the pointer.
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    hide();
}

void CaptureBadge::set_in_use(bool location, bool microphone, bool camera)
{
    if (location == m_location && microphone == m_microphone && camera == m_camera)
        return;
    m_location = location;
    m_microphone = microphone;
    m_camera = camera;

    QStringList uses;
    if (m_location)
        uses.append("your location");
    if (m_microphone)
        uses.append("your microphone");
    if (m_camera)
        uses.append("your camera");
    setAccessibleName(uses.isEmpty() ? QString() : "A page is using " + uses.join(", "));
    place();
    update();
}

QSize CaptureBadge::sizeHint() const
{
    auto count = icon_count();
    return { 2 * PADDING + count * ICON_SIZE + max(0, count - 1) * ICON_GAP, 2 * PADDING + ICON_SIZE };
}

void CaptureBadge::place()
{
    if (!parentWidget())
        return;
    auto size = sizeHint();
    setGeometry(parentWidget()->width() - size.width() - WINDOW_MARGIN, WINDOW_MARGIN, size.width(), size.height());
}

void CaptureBadge::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    auto const& chrome = Theme::chrome(*this);

    // NB: A native surface is opaque, so its corners are square.
    painter.fillRect(rect(), chrome.toolbar);
    painter.setPen(chrome.divider);
    painter.drawRect(rect().adjusted(0, 0, -1, -1));

    auto x = PADDING;
    for (auto [in_use, icon] : { std::pair { m_location, ChromeIcon::Location }, std::pair { m_microphone, ChromeIcon::Microphone }, std::pair { m_camera, ChromeIcon::Camera } }) {
        if (!in_use)
            continue;
        create_chrome_icon(icon, chrome.text).paint(&painter, QRect(x, PADDING, ICON_SIZE, ICON_SIZE));
        x += ICON_SIZE + ICON_GAP;
    }
}

}
