#pragma once
#include <cstddef>
#include <cstdint>

// SipHash-2-4: en kort signatur som bara den som har nyckeln kan räkna ut.
uint64_t siphash(const uint8_t key[16], const uint8_t *data, size_t size);
