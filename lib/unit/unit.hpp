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

// ALL VALUES ARE PRELIMINARY and must be set from logs of the real heater.
struct Limits {
    float activeAmps = 0.5f;    // Above this, the heater is working
    float litC = 60;            // The exhaust is at least this hot once it has ignited
    float litRiseC = 40;        // and has risen at least this much during the start
    float hotC = 120;           // No current while the exhaust is hotter than this is a fault
    float reheatC = 25;         // A rise this large while cooling means it is running again
    float changeAmps = 0.4f;    // A change this large counts as a reaction to stop
    uint32_t onMs = 3000;       // The current must be high for this long
    uint32_t offMs = 5000;      // or low for this long before it counts
    uint32_t sensorMs = 5000;   // Readings may be missing for this long
    uint32_t observeMs = 30000; // Time to judge a heater that is already working
    uint32_t startMs = 600000;  // Longest time for a start
    uint32_t reactMs = 1000;    // A reaction must be visible for this long
    uint32_t wakeMs = 2000;     // From M to ON/OFF. The screen stays on for 5 minutes
    uint32_t waitMs = 15000;    // Longest wait for a reaction to ON/OFF
    uint32_t quietMs = 20000;   // Pause after a command, so that the state is certain before the next
    // Decided by the user, not a guess: a heater started with the remote runs this long without contact
    uint32_t contactMs = 2 * 60 * 60 * 1000;
    uint32_t retryMs = 10 * 60 * 1000; // Time between attempts if that stop does not work
};

class Unit {
public:
    explicit Unit(const Limits &limits = Limits()) : limits_(limits) {}

    // Called several times a second. The returned button must be sent once, now.
    Button update(const Sample &sample, uint32_t now);
    // False if the command does not fit the state or if the last one is not finished.
    bool request(model::Request request, uint32_t now);

    // Call for every valid message from the remote.
    void contact(uint32_t now) { contactAt_ = now; stopTried_ = false; }

    model::Heater state() const { return state_; }
    bool ready() const { return phase_ == Phase::Idle; }

private:
    enum class Phase : uint8_t { Idle, Begin, Wake, Wait, Quiet };

    void enter(model::Heater state, uint32_t now);
    void watchContact(uint32_t now);
    void estimate(const Sample &sample, uint32_t now);
    Button press(const Sample &sample, uint32_t now);
    void next(Phase phase, uint32_t now) { phase_ = phase; phaseAt_ = now; }

    Limits limits_;
    // State
    model::Heater state_ = model::Heater::Unknown;
    bool started_ = false, missing_ = false, active_ = false, idleInFault_ = false;
    uint32_t enteredAt_ = 0, missingAt_ = 0, activeAt_ = 0;
    float first_ = 0, lowest_ = 0, highest_ = 0; // Exhaust temperatures since the state changed
    // Contact with the remote
    bool remoteStart_ = false, stopTried_ = false;
    uint32_t contactAt_ = 0, stopTriedAt_ = 0;
    // Presses
    Phase phase_ = Phase::Idle;
    model::Request request_ = model::Request::None;
    uint32_t phaseAt_ = 0, reactingAt_ = 0, averagedAt_ = 0;
    bool reacting_ = false, haveAverage_ = false;
    float average_ = 0;
};

} // namespace unit
