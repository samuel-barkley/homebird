/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <UI/Qt/ChromeReveal.h>
#include <UI/Qt/Motion.h>
#include <UI/Qt/SystemAppearance.h>

#include <QTimer>
#include <QVariantAnimation>
#include <cmath>

namespace Ladybird {

// How long Option or Alt has to be down alone before the chrome shows. Shorter than a deliberate press, and longer
// than the gap between the key going down and the letter of a shortcut, such as Option+E, that follows it.
static constexpr int KEY_HOLD_DELAY_MS = 130;

ChromeReveal::ChromeReveal(QObject* parent)
    : QObject(parent)
{
    m_key_timer = new QTimer(this);
    m_key_timer->setSingleShot(true);
    m_key_timer->setInterval(KEY_HOLD_DELAY_MS);
    connect(m_key_timer, &QTimer::timeout, this, [this] {
        if (m_key_is_down)
            set_hold(ChromeHold::Key, true);
    });

    m_animation = new QVariantAnimation(this);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](QVariant const& value) {
        // NB: Setting the next run's values reports them as of where the last run ended.
        if (m_animation->state() != QAbstractAnimation::Running)
            return;
        set_progress(value.toReal());
    });
    connect(m_animation, &QAbstractAnimation::finished, this, [this] {
        if (m_state == State::Revealing)
            m_state = State::Shown;
        else if (m_state == State::Concealing)
            m_state = State::Hidden;
    });
}

void ChromeReveal::key_went_down()
{
    if (m_key_is_down)
        return;
    m_key_is_down = true;
    m_key_timer->start();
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
    auto holds = held ? (m_holds | static_cast<unsigned>(hold)) : (m_holds & ~static_cast<unsigned>(hold));
    if (holds == m_holds)
        return;
    m_holds = holds;
    update_target();
}

void ChromeReveal::reset()
{
    m_key_is_down = false;
    m_key_timer->stop();
    m_holds = 0;
    m_animation->stop();
    m_state = State::Hidden;
    set_progress(0);
}

void ChromeReveal::update_target()
{
    auto wanted = m_holds != 0;
    if (wanted && (m_state == State::Hidden || m_state == State::Concealing))
        animate_to(1);
    else if (!wanted && (m_state == State::Shown || m_state == State::Revealing))
        animate_to(0);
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
    if (on_progress_changed)
        on_progress_changed();
}

}
