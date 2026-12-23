#pragma once
#include <cstdint>

// Omräkning från sensorernas råvärden. Ingen hårdvara, så det går att testa på datorn.
namespace convert {

// Shunten: 50 A ger 75 mV. Ändra här om märkningen är en annan.
constexpr float ShuntAmps = 50.0f;
constexpr float ShuntMillivolts = 75.0f;

// INA226: 2,5 uV per steg över shunten, 1,25 mV per steg för spänningen.
constexpr float current(int16_t raw) { return raw * 0.0025f * ShuntAmps / ShuntMillivolts; }
constexpr float busVoltage(uint16_t raw) { return raw * 0.00125f; }

enum class Thermocouple { Ok, Open, NoReply };

// MAX6675: bit 15 och 1 är alltid 0, bit 14-3 är temperaturen i steg om 0,25 grader,
// bit 2 är 1 när termoelementet inte är anslutet.
inline Thermocouple thermocoupleStatus(uint16_t raw) {
    if (raw & 0x8002) return Thermocouple::NoReply;
    return raw & 0x0004 ? Thermocouple::Open : Thermocouple::Ok;
}
constexpr float thermocoupleCelsius(uint16_t raw) { return ((raw >> 3) & 0x0FFF) * 0.25f; }

} // namespace convert
