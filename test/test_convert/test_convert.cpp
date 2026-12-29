#include "convert.hpp"
#include <unity.h>

using namespace convert;

void setUp() {}
void tearDown() {}

void test_current() {
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, current(0));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 50.0f, current(30000));   // 75 mV
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.0f, current(6000));    // 15 mV
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -10.0f, current(-6000));  // The shunt is reversed
}

void test_swapped_wires() {
    TEST_ASSERT_TRUE(std::isnan(heaterCurrent(-9.0f)));
    TEST_ASSERT_TRUE(std::isnan(heaterCurrent(NAN)));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, -0.01f, heaterCurrent(-0.01f)); // Noise around zero
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 9.0f, heaterCurrent(9.0f));
}

void test_bus_voltage() {
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.0f, busVoltage(9600));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 36.0f, busVoltage(28800));
}

void test_thermocouple() {
    TEST_ASSERT_TRUE(thermocoupleStatus(0x0000) == Thermocouple::Ok);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 25.0f, thermocoupleCelsius(100 << 3));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1023.75f, thermocoupleCelsius(0x7FF8));
    TEST_ASSERT_TRUE(thermocoupleStatus(0x7FF8) == Thermocouple::Ok);
    TEST_ASSERT_TRUE(thermocoupleStatus((100 << 3) | 4) == Thermocouple::Open);
    TEST_ASSERT_TRUE(thermocoupleStatus(0xFFFF) == Thermocouple::NoReply);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_current);
    RUN_TEST(test_swapped_wires);
    RUN_TEST(test_bus_voltage);
    RUN_TEST(test_thermocouple);
    return UNITY_END();
}
