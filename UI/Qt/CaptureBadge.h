/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/kmalloc.h>

#include <QWidget>

namespace Ladybird {

// While the chrome hides itself, nothing shows that a page is using the camera, the microphone or the location: the tabs
// are out of sight, and the address field is in a card that is closed. This badge, in the corner of the window, shows
// it, for as long as the chrome is hidden.
class CaptureBadge final : public QWidget {
public:
    AK_ALLOC_WITH_KMALLOC;

    explicit CaptureBadge(QWidget& parent);

    // What is in use, in any of the window's tabs.
    void set_in_use(bool location, bool microphone, bool camera);
    bool is_in_use() const { return m_location || m_microphone || m_camera; }

    // Where the badge goes in its parent, which it keeps to the top right corner of.
    void place();

    virtual QSize sizeHint() const override;

private:
    virtual void paintEvent(QPaintEvent*) override;

    int icon_count() const { return (m_location ? 1 : 0) + (m_microphone ? 1 : 0) + (m_camera ? 1 : 0); }

    bool m_location { false };
    bool m_microphone { false };
    bool m_camera { false };
};

}
