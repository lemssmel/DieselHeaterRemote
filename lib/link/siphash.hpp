#pragma once
#include <cstddef>
#include <cstdint>

// SipHash-2-4: a short signature that only someone with the key can compute.
uint64_t siphash(const uint8_t key[16], const uint8_t *data, size_t size);
