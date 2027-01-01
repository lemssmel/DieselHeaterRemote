#include "unit.hpp"

using model::Heater;
using model::Request;

namespace unit {

void Unit::enter(Heater state, uint32_t now, Glow glow) {
    state_ = state;
    enteredAt_ = now;
    glow_ = glow;
    idleInFault_ = false;
    lowestC_ = NAN;
    hot_.reset(false, now);
}

// The state comes from the current. The glow plug runs both at start and at stop, so what happened
// before decides what it means. A start ends with a higher current than the fan alone draws, and a
// stop ends with a fan that slows down.
void Unit::estimate(const Sample &s, uint32_t now) {
    if (std::isnan(s.amps)) {
        if (!missing_) missingAt_ = now;
        missing_ = true;
        if (state_ != Heater::Unknown && now - missingAt_ >= limits_.sensorMs) enter(Heater::Unknown, now);
        return;
    }
    const bool active = s.amps > limits_.idleAmps, glowing = s.amps > limits_.glowAmps;
    const bool running = s.amps >= limits_.runAmps && !glowing, slow = s.amps < limits_.coolAmps;
    if (missing_) { // We do not know what happened in between
        missing_ = false;
        active_.reset(active, now);
        glowing_.reset(glowing, now);
        running_.reset(running, now);
        slow_.reset(slow, now);
        steadyAt_ = now;
        steady_ = s.amps;
    }
    active_.set(active, now);
    glowing_.set(glowing, now);
    running_.set(running, now);
    slow_.set(slow, now);
    if (glowing || s.amps < 0.85f * steady_) {
        steadyAt_ = now;
        steady_ = glowing ? 0 : s.amps;
    }
    if (s.amps > steady_ && !glowing) steady_ = s.amps;

    const bool off = active_.held(false, limits_.offMs, now);
    const bool glow = glowing_.held(true, limits_.onMs, now);
    const bool again = glow && glow_ == Glow::Ended;
    if (glow) glow_ = Glow::On;
    else if (glow_ == Glow::On && glowing_.held(false, limits_.onMs, now)) glow_ = Glow::Ended;

    switch (state_) {
    case Heater::Unknown: // The glow plug alone does not tell whether it is starting or stopping
        if (off) enter(Heater::Off, now);
        else if (running_.held(true, limits_.observeMs, now) || (active && now - steadyAt_ >= limits_.steadyMs))
            enter(Heater::Running, now);
        break;
    case Heater::Off:
        if (active_.held(true, limits_.onMs, now)) {
            enter(Heater::Starting, now, glow_);
            break;
        }
        // Getting hot without current: the current sensor has probably come loose. Single readings can
        // be far too high. The exhaust temperature is not needed for anything else.
        if (std::isnan(lowestC_) || s.exhaustC < lowestC_) lowestC_ = s.exhaustC;
        hot_.set(s.exhaustC >= limits_.hotC && s.exhaustC >= lowestC_ + limits_.hotRiseC, now);
        if (hot_.held(true, limits_.hotMs, now)) enter(Heater::Fault, now);
        break;
    case Heater::Starting:
        if (off) enter(Heater::Fault, now); // Did not ignite, or cancelled on site
        else if (glow_ == Glow::Ended && running_.held(true, limits_.litMs, now)) enter(Heater::Running, now);
        else if (now - enteredAt_ >= limits_.startMs) // Still working long after the glow plug: low power
            enter(glow_ == Glow::Ended ? Heater::Running : Heater::Fault, now);
        break;
    case Heater::Running:
        if (off) enter(Heater::Fault, now); // Stopped without cooling
        else if (glow) enter(Heater::Cooling, now, Glow::On);
        else if (slow_.held(true, limits_.coolMs, now)) enter(Heater::Cooling, now, Glow::Ended);
        break;
    case Heater::Cooling:
        if (off) enter(Heater::Off, now);
        else if (again) enter(Heater::Starting, now, Glow::On);
        else if (now - enteredAt_ >= limits_.observeMs && running_.held(true, limits_.observeMs, now))
            enter(Heater::Running, now); // It did not stop after all
        break;
    case Heater::Fault: // Stays until someone has started the heater on site
        if (off) idleInFault_ = true;
        if (idleInFault_ && active_.held(true, limits_.onMs, now)) enter(Heater::Starting, now, glow_);
        break;
    }
}

bool Unit::request(Request request, uint32_t now) {
    if (!ready() || request == Request::None || request != model::allowed(state_)) return false;
    request_ = request;
    reacting_ = false;
    next(Phase::Begin, now);
    return true;
}

// ON/OFF only turns on the panel's screen if it is off, and otherwise starts or stops the heater.
// M is therefore sent first. It turns on the screen but neither starts nor stops anything, so that
// ON/OFF is needed exactly once, whether the screen was on or not.
Button Unit::press(const Sample &s, uint32_t now) {
    if (std::isnan(s.amps)) return Button::None;

    switch (phase_) {
    case Phase::Idle: { // Normal current to compare with, averaged over about 10 s
        const float dt = haveAverage_ ? (now - averagedAt_) / 1000.0f : 0;
        average_ = haveAverage_ ? average_ + (s.amps - average_) * (dt < 10 ? dt / 10 : 1) : s.amps;
        haveAverage_ = true;
        averagedAt_ = now;
        break;
    }
    case Phase::Begin:
        if (request_ != model::allowed(state_)) {
            phase_ = Phase::Idle;
            break;
        }
        if (!haveAverage_) average_ = s.amps; // Right after an earlier command
        next(Phase::Wake, now);
        return Button::M;
    case Phase::Wake:
        if (now - phaseAt_ < limits_.wakeMs) break;
        // Someone else may have got there first, or a sensor may be missing.
        if (request_ != model::allowed(state_) || (request_ == Request::Start && s.amps > limits_.idleAmps)) {
            next(Phase::Quiet, now);
            break;
        }
        next(Phase::Wait, now);
        return Button::OnOff;
    case Phase::Wait: {
        const bool reaction = request_ == Request::Start ? s.amps > limits_.idleAmps
                                                         : std::fabs(s.amps - average_) > limits_.changeAmps;
        if (reaction && !reacting_) reactingAt_ = now;
        reacting_ = reaction;
        if (reaction && now - reactingAt_ >= limits_.reactMs) {
            if (request_ == Request::Stop && (state_ == Heater::Starting || state_ == Heater::Running))
                enter(Heater::Cooling, now);
            next(Phase::Quiet, now);
        } else if (now - phaseAt_ >= limits_.waitMs) {
            // The glow plug may stay on when a start is cancelled, so nothing shows. Allow no more presses
            // until it is clear. If the heater did not hear, the state becomes Running later.
            if (request_ == Request::Stop && state_ == Heater::Starting) enter(Heater::Cooling, now);
            next(Phase::Quiet, now);
        }
        break;
    }
    case Phase::Quiet:
        if (now - phaseAt_ < limits_.quietMs) break;
        phase_ = Phase::Idle;
        haveAverage_ = false;
        break;
    }
    return Button::None;
}

Button Unit::update(const Sample &sample, uint32_t now) {
    estimate(sample, now);
    return press(sample, now);
}

} // namespace unit
