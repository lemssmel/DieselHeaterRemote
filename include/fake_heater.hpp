#pragma once
#include <cmath>
#include <cstdint>

// Pretend heater with a panel, for tests and the simulator. It has the same buttons as the original
// remote: any button turns on the screen, and ON/OFF starts or stops the heater if it is already on.
// Current, temperatures and times are made up, and it starts faster than a real heater.
class FakeHeater {
public:
    enum class State : uint8_t { Off, Starting, Running, Cooling };

    uint32_t screenMs = 300000; // How long the screen stays on, from the manual
    bool shutdownGlow = true;   // The glow plug also runs at shutdown
    bool lights = true;         // Ignites when started
    bool deaf = false;          // Does not hear the radio
    float airC = 7.5f, exhaustC = 8;

    void pressM(uint32_t now) { // Only turns on the screen here. The settings are not included.
        if (deaf) return;
        advance(now);
        screenAt_ = now;
        lit_ = true;
    }

    void press(uint32_t now) { // ON/OFF
        if (deaf) return;
        advance(now);
        const bool awake = screenOn(now);
        screenAt_ = now;
        lit_ = true;
        if (!awake) return;
        if (state_ == State::Off) enter(State::Starting, now);
        else if (state_ != State::Cooling) enter(State::Cooling, now);
    }

    void advance(uint32_t now) {
        while (now - time_ >= 100) {
            time_ += 100;
            const uint32_t in = time_ - since_;
            const bool burning = state_ == State::Running || (state_ == State::Starting && lights && in > 15000);
            const float target = burning ? 185 : 8, seconds = burning ? 30 : 45;
            exhaustC += (target - exhaustC) * 0.1f / seconds;
            airC += ((state_ == State::Running ? 24.0f : 7.5f) - airC) * 0.1f / 60;
            if (state_ == State::Starting && exhaustC > 70) enter(State::Running, time_);
            if (state_ == State::Starting && !lights && in > 60000) enter(State::Off, time_); // Gives up
            if (state_ == State::Cooling && in > 15000 && exhaustC < 45) enter(State::Off, time_);
        }
    }

    float amps() const {
        const float ripple = 0.1f * std::sin(time_ * 0.003f);
        switch (state_) {
        case State::Starting: return 9.4f + ripple;
        case State::Running: return 1.5f + ripple;
        case State::Cooling: return (shutdownGlow && time_ - since_ < 10000 ? 8.5f : 2.2f) + ripple;
        case State::Off: break;
        }
        return 0.03f;
    }
    float volts() const { return 12.8f - amps() * 0.07f; }
    State state() const { return state_; }
    bool screenOn(uint32_t now) const { return lit_ && now - screenAt_ < screenMs; }

private:
    void enter(State state, uint32_t now) { state_ = state; since_ = now; }

    State state_ = State::Off;
    bool lit_ = false;
    uint32_t since_ = 0, time_ = 0, screenAt_ = 0;
};
