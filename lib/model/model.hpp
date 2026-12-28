#pragma once
#include <cmath>
#include <cstdint>

// Det som båda enheterna behöver känna till om värmaren.
namespace model {

enum class Heater : uint8_t { Unknown, Off, Starting, Running, Cooling, Fault };
enum class Request : uint8_t { None, Start, Stop };

// NAN betyder att värdet saknas.
struct Status {
    bool received = false;
    uint32_t receivedMs = 0;
    Heater heater = Heater::Unknown;
    float airC = NAN, exhaustC = NAN, volts = NAN, amps = NAN;
};

// Originalkontrollen har samma knapp för start och stopp. Därför är bara det kommando tillåtet
// som passar värmarens status.
inline Request allowed(Heater heater) {
    switch (heater) {
    case Heater::Off: return Request::Start;
    case Heater::Starting:
    case Heater::Running: return Request::Stop;
    default: return Request::None;
    }
}

} // namespace model
