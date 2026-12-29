#pragma once
#include "cc1101.hpp"
#include "heater_frame.hpp"

// Sends one press of a button on the original remote. False if the transmitter does not start.
// worstUs is the largest timing error.
inline bool transmitPress(Cc1101 &radio, uint64_t code, unsigned frames, uint32_t &worstUs) {
    worstUs = 0;
    if (!heater::validCode(code) || !radio.startTransmit()) return false;
    // Waits until fixed points in time, so that small errors do not add up.
    auto waitUntil = [](uint32_t us) { while (int32_t(micros() - us) < 0) {} };
    uint32_t next = micros();
    for (unsigned frame = 0; frame < frames; ++frame) {
        for (size_t bit = 0; bit < heater::FrameBits; ++bit) {
            const heater::Pulse pulse = heater::pulse(code, bit);
            radio.carrier(true);
            const uint32_t late = micros() - next;
            if (late > worstUs) worstUs = late;
            next += pulse.onUs;
            waitUntil(next);
            radio.carrier(false);
            next += pulse.offUs;
            waitUntil(next);
        }
    }
    radio.stop();
    return true;
}
