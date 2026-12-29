#include "unit.hpp"

using model::Heater;
using model::Request;

namespace unit {

void Unit::enter(Heater state, uint32_t now) {
    state_ = state;
    enteredAt_ = now;
    started_ = false; // The temperatures start over with the next sample
}

void Unit::estimate(const Sample &s, uint32_t now) {
    if (std::isnan(s.amps) || std::isnan(s.exhaustC)) {
        if (!missing_) missingAt_ = now;
        missing_ = true;
        if (state_ != Heater::Unknown && now - missingAt_ >= limits_.sensorMs) enter(Heater::Unknown, now);
        return;
    }
    if (missing_) {
        missing_ = false;
        activeAt_ = now; // We do not know what happened in between
        if (state_ == Heater::Unknown) enter(Heater::Unknown, now);
    }
    const bool active = s.amps > limits_.activeAmps;
    if (active != active_) {
        active_ = active;
        activeAt_ = now;
    }
    if (!started_) {
        started_ = true;
        if (state_ == Heater::Unknown) enteredAt_ = activeAt_ = now;
        first_ = lowest_ = highest_ = s.exhaustC;
        idleInFault_ = false;
    }
    if (s.exhaustC < lowest_) lowest_ = s.exhaustC;
    if (s.exhaustC > highest_) highest_ = s.exhaustC;

    const bool on = active && now - activeAt_ >= limits_.onMs;
    const bool off = !active && now - activeAt_ >= limits_.offMs;
    const Heater stopped = s.exhaustC > limits_.hotC ? Heater::Fault : Heater::Off;

    switch (state_) {
    case Heater::Unknown:
        if (off) {
            enter(stopped, now);
        } else if (on && now - enteredAt_ >= limits_.observeMs) {
            if (s.exhaustC < first_ - 5) enter(Heater::Cooling, now);
            else enter(s.exhaustC >= limits_.litC ? Heater::Running : Heater::Starting, now);
        }
        break;
    case Heater::Off:
        if (on) enter(Heater::Starting, now);
        // Getting hot without current: the current sensor has probably come loose.
        else if (s.exhaustC >= limits_.litC && s.exhaustC >= lowest_ + limits_.litRiseC) enter(Heater::Fault, now);
        break;
    case Heater::Starting:
        if (off || now - enteredAt_ >= limits_.startMs) enter(Heater::Fault, now); // Did not ignite
        else if (s.exhaustC >= limits_.litC && s.exhaustC >= lowest_ + limits_.litRiseC)
            enter(Heater::Running, now);
        break;
    case Heater::Running:
        if (off) enter(stopped, now);
        else if (s.exhaustC < limits_.litC - 10 || s.exhaustC < highest_ / 2) enter(Heater::Cooling, now);
        break;
    case Heater::Cooling:
        if (off) enter(stopped, now);
        else if (s.exhaustC >= lowest_ + limits_.reheatC) enter(Heater::Running, now);
        break;
    case Heater::Fault: // Stays until someone has started the heater on site
        if (off) idleInFault_ = true;
        if (on && idleInFault_) enter(Heater::Starting, now);
        break;
    }
}

bool Unit::request(Request request, uint32_t now) {
    if (!ready() || request == Request::None || request != model::allowed(state_)) return false;
    if (request == Request::Start) {
        remoteStart_ = true;
        contact(now);
    }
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
        if (request_ != model::allowed(state_) || (request_ == Request::Start && s.amps > limits_.activeAmps)) {
            next(Phase::Quiet, now);
            break;
        }
        next(Phase::Wait, now);
        return Button::OnOff;
    case Phase::Wait: {
        const bool reaction = request_ == Request::Start ? s.amps > limits_.activeAmps
                                                         : std::fabs(s.amps - average_) > limits_.changeAmps;
        if (reaction && !reacting_) reactingAt_ = now;
        reacting_ = reaction;
        if (reaction && now - reactingAt_ >= limits_.reactMs) {
            if (request_ == Request::Stop && (state_ == Heater::Starting || state_ == Heater::Running))
                enter(Heater::Cooling, now);
            next(Phase::Quiet, now);
        } else if (now - phaseAt_ >= limits_.waitMs) {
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

// Stops a heater that was started with the remote if contact has been lost for too long.
// A heater started from its own panel is left alone.
void Unit::watchContact(uint32_t now) {
    if (!remoteStart_ || !ready()) return;
    if (state_ == Heater::Off || state_ == Heater::Fault) {
        remoteStart_ = false;
        return;
    }
    if (now - contactAt_ < limits_.contactMs || (stopTried_ && now - stopTriedAt_ < limits_.retryMs)) return;
    if (request(Request::Stop, now)) {
        stopTried_ = true;
        stopTriedAt_ = now;
    }
}

Button Unit::update(const Sample &sample, uint32_t now) {
    estimate(sample, now);
    watchContact(now);
    return press(sample, now);
}

} // namespace unit
