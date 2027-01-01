#pragma once
#include <cmath>
#include <cstdint>

// Pretend heater with a panel, for tests and the simulator. It has the same buttons as the original
// remote: any button turns on the screen, and ON/OFF starts or stops the heater if it is already on.
// Currents and times are from a log of the real heater. The temperatures, the failed start and a
// stop without the glow plug are made up.
class FakeHeater {
public:
    enum class State : uint8_t { Off, Starting, Running, Cooling };

    uint32_t glowMs = 208000;   // At start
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
            const bool burning = state_ == State::Running || (state_ == State::Starting && lights && in > glowMs / 2);
            const float target = burning ? 185 : 8, seconds = burning ? 30 : 90;
            exhaustC += (target - exhaustC) * 0.1f / seconds;
            airC += ((state_ == State::Running ? 24.0f : 7.5f) - airC) * 0.1f / 60;
            if (state_ == State::Starting && in > glowMs) {
                enter(lights ? State::Running : State::Cooling, time_);
                if (!lights) since_ -= StopGlowMs; // Gives up: only the fan
            }
            if (state_ == State::Cooling && in > StopGlowMs + FanMs) enter(State::Off, time_);
        }
    }

    float amps() const {
        const float s = (time_ - since_) / 1000.0f, ripple = 0.1f * std::sin(time_ * 0.003f);
        switch (state_) {
        case State::Starting: return (s < 24 ? 3.0f + s * 0.19f : 7.6f) + ripple;
        case State::Running: return (s < 28 ? 1.4f + s * 0.05f : 2.8f) + ripple;
        case State::Cooling: {
            if (shutdownGlow && s < StopGlowMs / 1000) return (s < 2 ? 4.0f : 5.5f + s * 0.035f) + ripple;
            const float fan = s - (shutdownGlow ? StopGlowMs / 1000 : 0);
            return fan < 25 ? 1.45f : std::fmax(0.32f, 1.45f * std::exp((25 - fan) / 75));
        }
        case State::Off: break;
        }
        return 0.1f;
    }
    float volts() const { return 12.8f - amps() * 0.07f; }
    State state() const { return state_; }
    bool screenOn(uint32_t now) const { return lit_ && now - screenAt_ < screenMs; }

private:
    static constexpr uint32_t StopGlowMs = 95000, FanMs = 160000;

    void enter(State state, uint32_t now) { state_ = state; since_ = now; }

    State state_ = State::Off;
    bool lit_ = false;
    uint32_t since_ = 0, time_ = 0, screenAt_ = 0;
};
