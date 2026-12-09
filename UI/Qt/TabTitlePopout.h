/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Function.h>
#include <AK/kmalloc.h>

#include <QRect>
#include <QString>
#include <QWidget>

class QTimer;

namespace Ladybird {

// The collapsed rail shows only favicons. When the pointer or the keyboard is on one, its tab's title slides out from the
// tab's card over the page, as if the tab grew sideways, and goes away when the pointer or the focus leaves.
class TabTitlePopout final : public QWidget {
public:
    AK_ALLOC_WITH_KMALLOC;

    explicit TabTitlePopout(QWidget& parent);

    // Shows the title beside a tab's card, which is given in the parent's coordinates. `selected` says whether the card is
    // the selected tab's, which is filled differently. Moving to another tab takes the place of the one before it.
    void show_for(QString const& title, QRect const& card, bool selected);
    // Hides after a moment, unless the pointer moves onto another tab first, so that crossing from one to the next doesn't
    // flicker.
    void hide_soon();
    void hide_now();

    QString const& title() const { return m_title; }

    // Called after the title has left a part of the page, which a page that is presented by the platform may not redraw
    // there until its next frame, leaving the title's picture behind.
    Function<void()> on_page_uncovered;

private:
    virtual void paintEvent(QPaintEvent*) override;

    QString m_title;
    bool m_selected { false };
    QTimer* m_hide_timer { nullptr };
};

}
