#pragma once
#include <Arduino.h>
#include <bootloader_random.h>

#include "siphash.hpp"

// Random numbers for the link. The ESP32's own generator is only truly random while WiFi or
// Bluetooth is on, or with the noise source below. The source disturbs the ADC, so it is only used
// at startup, for a seed.
class RandomSource {
public:
    void begin() { // Before the ADC is used
        bootloader_random_enable();
        esp_fill_random(seed_, sizeof seed_);
        bootloader_random_disable();
    }
    uint32_t next() {
        ++counter_;
        return uint32_t(siphash(seed_, reinterpret_cast<const uint8_t *>(&counter_), sizeof counter_));
    }

private:
    uint8_t seed_[16] = {};
    uint64_t counter_ = 0;
};
