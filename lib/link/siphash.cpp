#include "siphash.hpp"

namespace {
uint64_t rotate(uint64_t x, int bits) { return x << bits | x >> (64 - bits); }
uint64_t load(const uint8_t *p, size_t size = 8) {
    uint64_t x = 0;
    for (size_t i = 0; i < size; ++i) x |= uint64_t(p[i]) << (8 * i);
    return x;
}
void mix(uint64_t (&v)[4], int rounds) {
    while (rounds--) {
        v[0] += v[1]; v[1] = rotate(v[1], 13); v[1] ^= v[0]; v[0] = rotate(v[0], 32);
        v[2] += v[3]; v[3] = rotate(v[3], 16); v[3] ^= v[2];
        v[0] += v[3]; v[3] = rotate(v[3], 21); v[3] ^= v[0];
        v[2] += v[1]; v[1] = rotate(v[1], 17); v[1] ^= v[2]; v[2] = rotate(v[2], 32);
    }
}
} // namespace

uint64_t siphash(const uint8_t key[16], const uint8_t *data, size_t size) {
    const uint64_t k0 = load(key), k1 = load(key + 8);
    uint64_t v[4] = {k0 ^ 0x736f6d6570736575ULL, k1 ^ 0x646f72616e646f6dULL,
                     k0 ^ 0x6c7967656e657261ULL, k1 ^ 0x7465646279746573ULL};
    size_t i = 0;
    for (; i + 8 <= size; i += 8) {
        const uint64_t m = load(data + i);
        v[3] ^= m;
        mix(v, 2);
        v[0] ^= m;
    }
    const uint64_t last = load(data + i, size - i) | uint64_t(size) << 56;
    v[3] ^= last;
    mix(v, 2);
    v[0] ^= last;
    v[2] ^= 0xff;
    mix(v, 4);
    return v[0] ^ v[1] ^ v[2] ^ v[3];
}
