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

    // Hides at once and forgets everything that held the chrome. For the window losing the focus, where the key's
    // release goes to another window, and for page fullscreen.
    void reset();

    // Called each time the progress changes.
    Function<void()> on_progress_changed;

private:
    void update_target();
    void animate_to(qreal target);
    void set_progress(qreal);

    QTimer* m_key_timer { nullptr };
    QVariantAnimation* m_animation { nullptr };
    State m_state { State::Hidden };
    qreal m_progress { 0 };
    unsigned m_holds { 0 };
    bool m_key_is_down { false };
};

}
