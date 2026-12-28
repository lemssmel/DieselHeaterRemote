#include "heater_frame.hpp"
#include <unity.h>

using namespace heater;

void setUp() {}
void tearDown() {}

// Made-up code, not a real one: 1010 0101 1100 0011 1111 0000 0000 1111 1
static const uint64_t Example = 0xA5C3F00F8;

void test_pulses() {
    const char *bits = "101001011100001111110000000011111";
    for (size_t i = 0; i < FrameBits; ++i) {
        const Pulse p = pulse(Example, i);
        TEST_ASSERT_EQUAL_UINT32(bits[i] == '1' ? 256 : 747, p.onUs);
        if (i + 1 < FrameBits) TEST_ASSERT_EQUAL_UINT32(1000, p.onUs + p.offUs);
    }
    TEST_ASSERT_EQUAL_UINT32(7186, pulse(Example, FrameBits - 1).offUs);
}

void test_frame_period() {
    uint32_t total = 0;
    for (size_t i = 0; i < FrameBits; ++i) total += pulse(Example, i).onUs + pulse(Example, i).offUs;
    TEST_ASSERT_EQUAL_UINT32(39442, total); // Measured: about 39.41 ms
}

void test_valid_code() {
    TEST_ASSERT_TRUE(validCode(Example));
    TEST_ASSERT_FALSE(validCode(0));
    TEST_ASSERT_FALSE(validCode(Example | 1));           // More than 33 bits
    TEST_ASSERT_FALSE(validCode(0x1000000000ULL));       // More than nine hex digits
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_pulses);
    RUN_TEST(test_frame_period);
    RUN_TEST(test_valid_code);
    return UNITY_END();
}
