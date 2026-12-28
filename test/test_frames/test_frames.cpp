#include "frame_splitter.hpp"
#include <unity.h>

void setUp() {}
void tearDown() {}

void test_gap_ends_frame() {
    FrameSplitter f(2000);
    TEST_ASSERT_FALSE(f.ready(5000)); // Empty
    for (int i = 0; i < 24; ++i) {
        f.add(uint8_t(i), 1000 + i * 400);
        TEST_ASSERT_FALSE(f.ready(1000 + i * 400 + 399));
    }
    const uint32_t last = 1000 + 23 * 400;
    TEST_ASSERT_FALSE(f.ready(last + 1999));
    TEST_ASSERT_TRUE(f.ready(last + 2000));
    TEST_ASSERT_EQUAL(24, f.size());
    TEST_ASSERT_EQUAL_HEX8(0, f.data()[0]);
    TEST_ASSERT_EQUAL_HEX8(23, f.data()[23]);
    f.clear();
    TEST_ASSERT_FALSE(f.ready(last + 9000));
}

void test_full_buffer_is_ready() {
    FrameSplitter f(2000);
    for (size_t i = 0; i < FrameSplitter::Capacity; ++i) f.add(0x55, 100);
    TEST_ASSERT_TRUE(f.ready(100));
    f.add(0xAA, 100); // Must not write out of bounds
    TEST_ASSERT_EQUAL(FrameSplitter::Capacity, f.size());
}

void test_clock_wraps() {
    FrameSplitter f(2000);
    f.add(1, 0xFFFFFF00u);
    TEST_ASSERT_FALSE(f.ready(0x00000100u));
    TEST_ASSERT_TRUE(f.ready(0x00000700u));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_gap_ends_frame);
    RUN_TEST(test_full_buffer_is_ready);
    RUN_TEST(test_clock_wraps);
    return UNITY_END();
}
