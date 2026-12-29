#include "cc1101_link.hpp"
#include "link.hpp"
#include <unity.h>

using namespace cc1101link;

void setUp() {}
void tearDown() {}

static int reg(uint8_t address) {
    int found = -1;
    for (const Setting &s : Settings)
        if (s.reg == address) {
            TEST_ASSERT_EQUAL(-1, found); // Only once
            found = s.value;
        }
    TEST_ASSERT_NOT_EQUAL(-1, found);
    return found;
}

// The registers calculated back with the datasheet's formulas.
void test_settings() {
    const double crystal = 26e6;
    const double frequency = crystal / 65536 * (reg(0x0D) << 16 | reg(0x0E) << 8 | reg(0x0F));
    TEST_ASSERT_FLOAT_WITHIN(500, 434.4e6, frequency);
    const int m4 = reg(0x10);
    const double bandwidth = crystal / (8 * (4 + (m4 >> 4 & 3)) * (1 << (m4 >> 6)));
    TEST_ASSERT_FLOAT_WITHIN(500, 101.6e3, bandwidth);
    const double speed = (256 + reg(0x11)) * double(1 << (m4 & 15)) / double(1 << 28) * crystal;
    TEST_ASSERT_FLOAT_WITHIN(10, BitsPerSecond, speed);
    const int d = reg(0x15);
    const double deviation = crystal / 131072 * (8 + (d & 7)) * (1 << (d >> 4));
    TEST_ASSERT_FLOAT_WITHIN(100, 25.4e3, deviation);
    TEST_ASSERT_TRUE(frequency - bandwidth > 433.92e6 + 250e3);
    TEST_ASSERT_TRUE(frequency + bandwidth < 434.79e6);
}

void test_packets_fit() {
    TEST_ASSERT_EQUAL(MaxPayload, radiolink::Packet::Capacity);
    // A command, its answer and some margin before it is sent again.
    TEST_ASSERT_TRUE(airtimeMs(18) + airtimeMs(27) + 100 < radiolink::Remote::RetryMs);
}

void test_strength() {
    TEST_ASSERT_EQUAL(-74, dbm(0));
    TEST_ASSERT_EQUAL(-54, dbm(40));
    TEST_ASSERT_EQUAL(-138, dbm(128));
    TEST_ASSERT_EQUAL(-94, dbm(216));
}

void test_received() {
    uint8_t fifo[] = {3, 10, 20, 30, 50, 0x80};
    TEST_ASSERT_EQUAL(3, payloadSize(fifo, 6));
    TEST_ASSERT_EQUAL(0, payloadSize(fifo, 5));
    fifo[5] = 0x7F; // Wrong CRC
    TEST_ASSERT_EQUAL(0, payloadSize(fifo, 6));
    fifo[5] = 0x80;
    fifo[0] = 0;
    TEST_ASSERT_EQUAL(0, payloadSize(fifo, 6));
    fifo[0] = 255;
    TEST_ASSERT_EQUAL(0, payloadSize(fifo, 6));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_settings);
    RUN_TEST(test_packets_fit);
    RUN_TEST(test_strength);
    RUN_TEST(test_received);
    return UNITY_END();
}
