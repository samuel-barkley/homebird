/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <AK/Function.h>
#include <AK/kmalloc.h>

#include <QObject>

class QTimer;
class QVariantAnimation;

namespace Ladybird {

// Why the toolbar and the tabs are kept shown. They stay shown while any of these holds.
enum class ChromeHold : unsigned {
    // Option or Alt is down, and was held long enough to be meant.
    Key = 1 << 0,
    // The address field or the tabs have the keyboard focus.
    Focus = 1 << 1,
    // The pointer was over the toolbar or the tabs when the last other hold went, and has not left them since.
    Pointer = 1 << 2,
    // A menu or a popover is open that hangs from the toolbar or the tabs.
    Popup = 1 << 3,
    // A tab is being dragged.
    Drag = 1 << 4,
    // The user chose to keep the toolbar and the tabs shown in this window.
    Pin = 1 << 5,
};

// How far the toolbar and the tabs are shown, from 0 (out of the window) to 1. It only decides this number. The
// TabWidget places the toolbar and the tabs by it, so that it is the one place that does.
//
// The chrome shows after Option or Alt has been held for a short while, and while anything holds it. With nothing
// holding it, it hides again. The motion is the chrome's own (see Motion.h), and with reduced motion, there is none.
class ChromeReveal final : public QObject {
public:
    AK_ALLOC_WITH_KMALLOC;

    enum class State {
        Hidden,
        Revealing,
        Shown,
        Concealing,
    };

    explicit ChromeReveal(QObject* parent);

    State state() const { return m_state; }
    qreal progress() const { return m_progress; }

    // Option or Alt went down by itself. The chrome shows after a delay, unless the key is used in a shortcut first.
    void key_went_down();
    void key_went_up();
    // Another key or a mouse button went down while Option or Alt was down: that is a shortcut or a character, not a
    // request for the chrome. One that is already shown stays until the key comes up.
    void key_was_used();

    void set_hold(ChromeHold, bool);
    bool is_held(ChromeHold hold) const { return (m_holds & static_cast<unsigned>(hold)) != 0; }

    // Whether the pointer is over the toolbar or the tabs, with some room around them. This never shows the chrome. It
    // only keeps it shown after the last other hold goes, until the pointer has been away for a moment.
    void pointer_moved(bool over_chrome);

    // Shows at once, without the slide, and holds it as for a popup. For a popover that hangs from the toolbar, which
    // has to be placed by where the toolbar is.
    void show_at_once_for_popup();

    // Hides at once and forgets everything that held the chrome. For the window losing the focus, where the key's
    // release goes to another window, and for page fullscreen.
    void reset();

    // Called each time the progress changes.
    Function<void()> on_progress_changed;

    // Where the pointer is now. The moves that tell of it can be missed, such as while a drag or a menu has the pointer,
    // so the pointer counts as over the chrome only if this agrees.
    Function<bool()> pointer_is_over_chrome_now;

private:
    void update_target();
    void animate_to(qreal target);
    void set_progress(qreal);

    bool is_on_screen() const { return m_state == State::Shown || m_state == State::Revealing; }

    QTimer* m_key_timer { nullptr };
    QTimer* m_pointer_timer { nullptr };
    QTimer* m_pointer_poll_timer { nullptr };
    QVariantAnimation* m_animation { nullptr };
    State m_state { State::Hidden };
    qreal m_progress { 0 };
    unsigned m_holds { 0 };
    bool m_key_is_down { false };
    bool m_pointer_is_over_chrome { false };
    bool m_is_notifying_progress { false };
    bool m_update_is_queued { false };
};

}
