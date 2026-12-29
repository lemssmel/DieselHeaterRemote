#include "field_menu.hpp"
#include <unity.h>

void setUp() {}
void tearDown() {}

void test_hold_sends_once() {
    FieldMenu menu;
    menu.ok(false, 0);
    TEST_ASSERT_FALSE(menu.ok(true, 100));
    TEST_ASSERT_FALSE(menu.ok(true, 1099));
    TEST_ASSERT_TRUE(menu.ok(true, 1100));
    for (uint32_t t = 1101; t < 20000; t += 7) TEST_ASSERT_FALSE(menu.ok(true, t));
    menu.ok(false, 20000);
    TEST_ASSERT_FALSE(menu.ok(true, 20001));
    TEST_ASSERT_TRUE(menu.ok(true, 21001));
}

void test_short_press_sends_nothing() {
    FieldMenu menu;
    menu.ok(false, 0);
    menu.ok(true, 100);
    TEST_ASSERT_FALSE(menu.ok(false, 1050));
    TEST_ASSERT_FALSE(menu.ok(true, 1200)); // The time starts over.
}

void test_held_at_startup_sends_nothing() {
    FieldMenu menu;
    for (uint32_t t = 0; t < 10000; t += 10) TEST_ASSERT_FALSE(menu.ok(true, t));
}

void test_on_off_takes_longer() {
    FieldMenu menu;
    menu.ok(false, 0);
    for (int i = 0; i < 3; ++i) menu.down();
    TEST_ASSERT_EQUAL(FieldMenu::OnOff, menu.selected());
    menu.ok(true, 0);
    TEST_ASSERT_FALSE(menu.ok(true, 1999));
    TEST_ASSERT_TRUE(menu.ok(true, 2000));
}

void test_selection_is_locked_during_hold() {
    FieldMenu menu;
    menu.ok(false, 0);
    menu.ok(true, 0);
    menu.up();
    menu.down();
    menu.down();
    TEST_ASSERT_EQUAL(FieldMenu::M, menu.selected());
}

void test_power_never_sends() {
    FieldMenu menu;
    TEST_ASSERT_EQUAL(0, menu.power());
    menu.ok(false, 0);
    menu.up();
    TEST_ASSERT_EQUAL(FieldMenu::Power, menu.selected());
    for (uint32_t t = 0; t < 10000; t += 10) TEST_ASSERT_FALSE(menu.ok(true, t));
    TEST_ASSERT_EQUAL(1, menu.power());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_hold_sends_once);
    RUN_TEST(test_short_press_sends_nothing);
    RUN_TEST(test_held_at_startup_sends_nothing);
    RUN_TEST(test_on_off_takes_longer);
    RUN_TEST(test_selection_is_locked_during_hold);
    RUN_TEST(test_power_never_sends);
    return UNITY_END();
}
