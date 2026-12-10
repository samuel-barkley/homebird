/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/TemporaryChange.h>
#include <LibWebView/Settings.h>
#include <UI/Qt/Application.h>
#include <UI/Qt/ChromeReveal.h>
#include <UI/Qt/Motion.h>
#include <UI/Qt/SystemAppearance.h>

#include <QTimer>
#include <QVariantAnimation>
#include <cmath>

namespace Ladybird {

// How long the pointer has to be away from the chrome, once it was the only thing keeping it shown, before it hides. The
// same as the window controls' reveal.
static constexpr int POINTER_LEAVE_DELAY_MS = 300;

ChromeReveal::ChromeReveal(QObject* parent)
    : QObject(parent)
{
    m_key_timer = new QTimer(this);
    m_key_timer->setSingleShot(true);
    connect(m_key_timer, &QTimer::timeout, this, [this] {
        if (m_key_is_down)
            set_hold(ChromeHold::Key, true);
    });

    m_pointer_timer = new QTimer(this);
    m_pointer_timer->setSingleShot(true);
    m_pointer_timer->setInterval(POINTER_LEAVE_DELAY_MS);
    connect(m_pointer_timer, &QTimer::timeout, this, [this] {
        set_hold(ChromeHold::Pointer, false);
    });

    // NB: Only polled while the pointer is what holds the chrome.
    m_pointer_poll_timer = new QTimer(this);
    m_pointer_poll_timer->setInterval(100);
    connect(m_pointer_poll_timer, &QTimer::timeout, this, [this] {
        if (pointer_is_over_chrome_now && !pointer_is_over_chrome_now())
            pointer_moved(false);
    });

    m_animation = new QVariantAnimation(this);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](QVariant const& value) {
        // NB: Setting the next run's values reports them as of where the last run ended.
        if (m_animation->state() != QAbstractAnimation::Running)
            return;
        set_progress(value.toReal());
    });
    connect(m_animation, &QAbstractAnimation::finished, this, [this] {
        // NB: Go by where the chrome is, not by what it was doing. If the animation was turned around while its last
        //     value was being handled, this is the end of the run that was replaced.
        if (m_progress >= 1)
            m_state = State::Shown;
        else if (m_progress <= 0)
            m_state = State::Hidden;
        update_target();
    });
}

void ChromeReveal::key_went_down()
{
    if (m_key_is_down)
        return;
    m_key_is_down = true;

    // NB: Read at each press, so that a change of the setting applies to the next one without a restart.
    auto delay = Application::settings().config_variable_as_integer<int>(WebView::ConfigVariableID::ChromeRevealDelay);
    if (delay <= 0) {
        set_hold(ChromeHold::Key, true);
        return;
    }
    m_key_timer->start(delay);
}

void ChromeReveal::key_went_up()
{
    m_key_is_down = false;
    m_key_timer->stop();
    set_hold(ChromeHold::Key, false);
}

void ChromeReveal::key_was_used()
{
    m_key_timer->stop();
}

void ChromeReveal::set_hold(ChromeHold hold, bool held)
{
    auto pointer = static_cast<unsigned>(ChromeHold::Pointer);
    auto holds = held ? (m_holds | static_cast<unsigned>(hold)) : (m_holds & ~static_cast<unsigned>(hold));
    if (holds == m_holds)
        return;

    // NB: The pointer was over the chrome when the last thing that held it went, so the chrome stays until it leaves.
    //     This is what lets go of the key with the pointer on a tab without the tab sliding away from under it.
    if (hold != ChromeHold::Pointer && (m_holds & ~pointer) != 0 && (holds & ~pointer) == 0 && m_pointer_is_over_chrome && is_on_screen()) {
        if (!pointer_is_over_chrome_now || pointer_is_over_chrome_now())
            holds |= pointer;
    }

    m_holds = holds;
    if (is_held(ChromeHold::Pointer)) {
        if (!m_pointer_poll_timer->isActive())
            m_pointer_poll_timer->start();
        if (m_pointer_is_over_chrome)
            m_pointer_timer->stop();
        else
            m_pointer_timer->start();
    } else {
        m_pointer_poll_timer->stop();
        m_pointer_timer->stop();
    }
    update_target();
}

void ChromeReveal::pointer_moved(bool over_chrome)
{
    m_pointer_is_over_chrome = over_chrome;
    if (!is_held(ChromeHold::Pointer))
        return;
    if (over_chrome)
        m_pointer_timer->stop();
    else if (!m_pointer_timer->isActive())
        m_pointer_timer->start();
}

void ChromeReveal::show_at_once_for_popup()
{
    m_holds |= static_cast<unsigned>(ChromeHold::Popup);
    m_animation->stop();
    m_state = State::Shown;
    set_progress(1);
}

void ChromeReveal::reset()
{
    m_key_is_down = false;
    m_key_timer->stop();
    m_pointer_timer->stop();
    m_pointer_poll_timer->stop();
    m_pointer_is_over_chrome = false;
    m_holds = 0;
    m_animation->stop();
    m_state = State::Hidden;
    set_progress(0);
}

void ChromeReveal::update_target()
{
    // NB: Placing the chrome as it moves can change what holds it, such as by moving the keyboard focus out of it. The
    //     animation must not be turned around from inside its own update, so that is done right after.
    if (m_is_notifying_progress) {
        if (!exchange(m_update_is_queued, true)) {
            QTimer::singleShot(0, this, [this] {
                m_update_is_queued = false;
                update_target();
            });
        }
        return;
    }

    auto wanted = m_holds != 0;
    auto is_heading_there = m_animation->state() == QAbstractAnimation::Running
        && (wanted ? m_state == State::Revealing : m_state == State::Concealing);
    if (is_heading_there)
        return;

    auto target = wanted ? 1.0 : 0.0;
    if (m_progress != target)
        animate_to(target);
    else
        m_state = wanted ? State::Shown : State::Hidden;
}

void ChromeReveal::animate_to(qreal target)
{
    auto revealing = target > m_progress;
    m_animation->stop();
    m_state = revealing ? State::Revealing : State::Concealing;

    auto distance = std::abs(target - m_progress);
    if (SystemAppearance::prefers_reduced_motion() || distance == 0) {
        m_state = revealing ? State::Shown : State::Hidden;
        set_progress(target);
        return;
    }

    m_animation->setStartValue(m_progress);
    m_animation->setEndValue(target);
    // NB: A motion that turns around part of the way, or that the chrome was already part of the way through, takes
    //     only as long as what is left of it.
    m_animation->setDuration(max(1, qRound((revealing ? Motion::SLOW : Motion::BASE) * distance)));
    m_animation->setEasingCurve(revealing ? Motion::enter_easing() : Motion::exit_easing());
    m_animation->start();
}

void ChromeReveal::set_progress(qreal progress)
{
    if (m_progress == progress)
        return;
    m_progress = progress;
    if (on_progress_changed) {
        TemporaryChange notifying { m_is_notifying_progress, true };
        on_progress_changed();
    }
}

}
