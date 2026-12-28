#pragma once
#include <cmath>
#include <cstdint>

// What both units need to know about the heater.
namespace model {

enum class Heater : uint8_t { Unknown, Off, Starting, Running, Cooling, Fault };
enum class Request : uint8_t { None, Start, Stop };

// NAN means the value is missing.
struct Status {
    bool received = false;
    uint32_t receivedMs = 0;
    Heater heater = Heater::Unknown;
    float airC = NAN, exhaustC = NAN, volts = NAN, amps = NAN;
};

// The original remote has the same button for start and stop. Only the command that fits the
// heater's state is therefore allowed.
inline Request allowed(Heater heater) {
    switch (heater) {
    case Heater::Off: return Request::Start;
    case Heater::Starting:
    case Heater::Running: return Request::Stop;
    default: return Request::None;
    }
}

} // namespace model
