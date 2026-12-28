#pragma once
#include "ui.hpp"

// Pretend heater for trying the menus without a radio. Times are shorter than in reality.
class DemoHeater {
public:
    void request(ui::Request request, uint32_t now) {
        if (ignore) return;
        if (request == ui::Request::Start && state_ == ui::Heater::Off) enter(ui::Heater::Starting, now);
        if (request == ui::Request::Stop && (state_ == ui::Heater::Starting || state_ == ui::Heater::Running))
            enter(ui::Heater::Cooling, now);
    }
    void fault(uint32_t now) { enter(ui::Heater::Fault, now); }
    void reset(uint32_t now) { enter(ui::Heater::Off, now); }

    ui::Status status(uint32_t now) {
        const uint32_t inState = now - since_;
        if (state_ == ui::Heater::Starting && inState > 12000) enter(ui::Heater::Running, now);
        if (state_ == ui::Heater::Cooling && inState > 15000) enter(ui::Heater::Off, now);
        while (now - stepped_ >= 100) {
            stepped_ += 100;
            const bool hot = state_ == ui::Heater::Running;
            const bool lit = hot || (state_ == ui::Heater::Starting && now - since_ > 6000);
            exhaust_ += ((lit ? 185.0f : 8.0f) - exhaust_) * 0.012f;
            air_ += ((hot ? 24.0f : 7.5f) - air_) * 0.003f;
        }
        ui::Status s;
        s.received = true;
        s.receivedMs = now;
        s.heater = state_;
        s.airC = air_;
        s.exhaustC = exhaust_;
        s.amps = state_ == ui::Heater::Starting ? 9.2f : state_ == ui::Heater::Running ? 1.4f
               : state_ == ui::Heater::Cooling ? 2.1f : 0.0f;
        s.volts = 12.8f - s.amps * 0.07f;
        return s;
    }

    bool ignore = false; // The heater does not react to commands.

private:
    void enter(ui::Heater state, uint32_t now) { state_ = state; since_ = now; }

    ui::Heater state_ = ui::Heater::Off;
    uint32_t since_ = 0, stepped_ = 0;
    float air_ = 7.5f, exhaust_ = 8.0f;
};
