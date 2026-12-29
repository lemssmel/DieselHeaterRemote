#pragma once
#include <cmath>
#include <cstdint>

// Conversion from raw sensor values. No hardware, so it can be tested on a computer.
namespace convert {

// The shunt: 50 A gives 75 mV. Change this if yours is marked differently.
constexpr float ShuntAmps = 50.0f;
constexpr float ShuntMillivolts = 75.0f;

// INA226: 2.5 uV per step across the shunt, 1.25 mV per step for the voltage.
constexpr float current(int16_t raw) { return raw * 0.0025f * ShuntAmps / ShuntMillivolts; }
constexpr float busVoltage(uint16_t raw) { return raw * 0.00125f; }

// The heater never gives current back. A clearly negative value means that the shunt's sense wires are
// swapped, and a running heater would then look as if it was off.
inline float heaterCurrent(float amps) { return amps < -0.3f ? NAN : amps; }

enum class Thermocouple { Ok, Open, NoReply };

// MAX6675: bits 15 and 1 are always 0, bits 14-3 are the temperature in steps of 0.25 degrees,
// bit 2 is 1 when the thermocouple is not connected.
inline Thermocouple thermocoupleStatus(uint16_t raw) {
    if (raw & 0x8002) return Thermocouple::NoReply;
    return raw & 0x0004 ? Thermocouple::Open : Thermocouple::Ok;
}
constexpr float thermocoupleCelsius(uint16_t raw) { return ((raw >> 3) & 0x0FFF) * 0.25f; }

} // namespace convert
