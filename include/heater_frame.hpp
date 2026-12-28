#pragma once
#include <cstddef>
#include <cstdint>

// The original remote's signal: OOK with pulse width coding, measured with an RTL-SDR on 433.92 MHz.
// A frame is 33 bits. 1 is a short pulse and 0 a long one. Each bit takes 1000 us, except the last,
// which is followed directly by the gap to the next frame.
namespace heater {

constexpr size_t FrameBits = 33;
constexpr uint32_t ShortPulseUs = 256;
constexpr uint32_t LongPulseUs = 747;
constexpr uint32_t BitPeriodUs = 1000;
constexpr uint32_t FrameGapUs = 7186;
constexpr unsigned FrameRepeats = 7; // A short press is 3-4 frames, a longer one is more.

struct Pulse {
    uint32_t onUs, offUs;
};

// Nine hex digits where the last three bits are padding.
constexpr bool validCode(uint64_t code) { return code != 0 && (code >> 36) == 0 && (code & 7) == 0; }

inline Pulse pulse(uint64_t code, size_t bit) {
    const uint32_t on = (code >> (35 - bit)) & 1 ? ShortPulseUs : LongPulseUs;
    return {on, bit + 1 == FrameBits ? FrameGapUs : BitPeriodUs - on};
}

} // namespace heater
