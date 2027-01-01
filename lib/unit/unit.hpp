#pragma once
#include <cstdint>

#include "model.hpp"

// The heater unit's logic: what is the heater doing, and when may the original remote's ON/OFF be sent?
// No hardware, so everything can be tested on a computer.
namespace unit {

struct Sample {
    float amps = NAN, exhaustC = NAN;
};

// A button on the original remote.
enum class Button : uint8_t { None, M, OnOff };

// Set from one log of the real heater at one power level, see test/test_unit/real_run.hpp.
// Values marked (guess) did not show in that log.
struct Limits {
    float idleAmps = 0.2f;       // Off draws 0.10-0.15 A, and the slowest fan 0.32 A
    float coolAmps = 0.45f;      // Only a fan that is stopping draws less than this (guess at low power)
    float runAmps = 2.0f;        // Running draws 2.6-2.9 A, and the fan alone at most 1.65 A
    float glowAmps = 4.5f;       // The glow plug is on: 5.5-9 A, both at start and at stop
    float changeAmps = 0.4f;     // A change this large counts as a reaction to stop
    float hotC = 60;             // Exhaust this hot
    float hotRiseC = 40;         // that has risen this much while off: the current sensor is loose (guess)
    uint32_t onMs = 3000;        // The current must be high for this long
    uint32_t offMs = 5000;       // or low for this long before it counts
    uint32_t coolMs = 10000;
    uint32_t sensorMs = 5000;    // Readings may be missing for this long
    uint32_t litMs = 10000;      // Running current for this long after the glow plug: it has ignited
    uint32_t observeMs = 30000;  // The same when we do not know what happened before
    uint32_t steadyMs = 120000;  // A steady lower current for this long is not a fan that is stopping
    uint32_t hotMs = 30000;
    uint32_t startMs = 600000;   // Longest time for a start. 218 s in the log
    uint32_t reactMs = 1000;     // A reaction must be visible for this long
    uint32_t wakeMs = 2000;      // From M to ON/OFF. The screen stays on for 5 minutes
    uint32_t waitMs = 15000;     // Longest wait for a reaction to ON/OFF. 1-2 s in the log
    uint32_t quietMs = 20000;    // Pause after a command, so that the state is certain before the next
};

// How long something has been true or false.
struct Signal {
    bool value = false;
    uint32_t at = 0;
    void reset(bool v, uint32_t now) { value = v; at = now; }
    void set(bool v, uint32_t now) { if (v != value) reset(v, now); }
    bool held(bool v, uint32_t ms, uint32_t now) const { return value == v && now - at >= ms; }
};

class Unit {
public:
    explicit Unit(const Limits &limits = Limits()) : limits_(limits) {}

    // Called several times a second. The returned button must be sent once, now.
    Button update(const Sample &sample, uint32_t now);
    // False if the command does not fit the state or if the last one is not finished.
    bool request(model::Request request, uint32_t now);

    model::Heater state() const { return state_; }
    bool ready() const { return phase_ == Phase::Idle; }

private:
    enum class Phase : uint8_t { Idle, Begin, Wake, Wait, Quiet };
    enum class Glow : uint8_t { NotSeen, On, Ended }; // In the current state

    void enter(model::Heater state, uint32_t now, Glow glow = Glow::NotSeen);
    void estimate(const Sample &sample, uint32_t now);
    Button press(const Sample &sample, uint32_t now);
    void next(Phase phase, uint32_t now) { phase_ = phase; phaseAt_ = now; }

    Limits limits_;
    // State
    model::Heater state_ = model::Heater::Unknown;
    Glow glow_ = Glow::NotSeen;
    bool missing_ = true, idleInFault_ = false;
    uint32_t enteredAt_ = 0, missingAt_ = 0, steadyAt_ = 0;
    Signal active_, glowing_, running_, slow_, hot_;
    float steady_ = 0, lowestC_ = NAN;
    // Presses
    Phase phase_ = Phase::Idle;
    model::Request request_ = model::Request::None;
    uint32_t phaseAt_ = 0, reactingAt_ = 0, averagedAt_ = 0;
    bool reacting_ = false, haveAverage_ = false;
    float average_ = 0;
};

} // namespace unit
