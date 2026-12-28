#pragma once
#include <cstddef>
#include <cstdint>

// Originalkontrollens signal: OOK med pulslängdskodning, uppmätt med RTL-SDR på 433,92 MHz.
// En ram är 33 bitar. 1 är en kort puls och 0 en lång. Varje bit tar 1000 us, utom den sista,
// som följs direkt av pausen till nästa ram.
namespace heater {

constexpr size_t FrameBits = 33;
constexpr uint32_t ShortPulseUs = 256;
constexpr uint32_t LongPulseUs = 747;
constexpr uint32_t BitPeriodUs = 1000;
constexpr uint32_t FrameGapUs = 7186;
constexpr unsigned FrameRepeats = 7; // Antalet vid ett kort tryck är inte fastställt.

struct Pulse {
    uint32_t onUs, offUs;
};

// Nio hexsiffror där de tre sista bitarna är utfyllnad.
constexpr bool validCode(uint64_t code) { return code != 0 && (code >> 36) == 0 && (code & 7) == 0; }

inline Pulse pulse(uint64_t code, size_t bit) {
    const uint32_t on = (code >> (35 - bit)) & 1 ? ShortPulseUs : LongPulseUs;
    return {on, bit + 1 == FrameBits ? FrameGapUs : BitPeriodUs - on};
}

} // namespace heater
