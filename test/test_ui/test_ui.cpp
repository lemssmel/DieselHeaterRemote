#include "ui.hpp"
#include <initializer_list>
#include <unity.h>

using namespace ui;

void setUp() {}
void tearDown() {}

static void status(Ui &menu, Heater heater, uint32_t now) {
    Status s;
    s.received = true;
    s.receivedMs = now;
    s.heater = heater;
    menu.setStatus(s);
    menu.update(now);
}
#define SCREEN(expected, menu) TEST_ASSERT_TRUE(menu.screen() == Screen::expected)
#define REQUEST(expected, menu) TEST_ASSERT_TRUE(menu.takeRequest() == Request::expected)

void test_start_needs_yes() {
    Ui menu;
    status(menu, Heater::Off, 0);
    menu.press(Button::Ok, 10);
    SCREEN(Confirm, menu);
    TEST_ASSERT_FALSE(menu.yesSelected());
    menu.press(Button::Ok, 20); // No is preselected
    SCREEN(Status, menu);
    REQUEST(None, menu);

    menu.press(Button::Ok, 30);
    menu.press(Button::Up, 40);
    menu.press(Button::Ok, 50);
    SCREEN(Waiting, menu);
    REQUEST(Start, menu);
    REQUEST(None, menu); // Only once
    menu.press(Button::Ok, 60);
    menu.press(Button::Ok, 70);
    REQUEST(None, menu);
    status(menu, Heater::Starting, 1000);
    SCREEN(Status, menu);
}

void test_stop() {
    for (Heater heater : {Heater::Starting, Heater::Running}) {
        Ui menu;
        status(menu, heater, 0);
        menu.press(Button::Ok, 10);
        menu.press(Button::Ok, 20);
        REQUEST(Stop, menu);
        status(menu, Heater::Cooling, 1000);
        SCREEN(Status, menu);
    }
}

void test_no_command_when_state_does_not_allow_it() {
    for (Heater heater : {Heater::Unknown, Heater::Cooling, Heater::Fault}) {
        Ui menu;
        status(menu, Heater::Off, 0);
        status(menu, heater, 1);
        if (menu.screen() == Screen::Message) menu.press(Button::Ok, 5);
        menu.press(Button::Ok, 10);
        SCREEN(Message, menu);
        menu.press(Button::Up, 20);
        menu.press(Button::Down, 30);
        REQUEST(None, menu);
    }
}

void test_old_status_is_unknown() {
    Ui menu;
    status(menu, Heater::Off, 0);
    menu.press(Button::Ok, Ui::ContactMs - 10);
    menu.press(Button::Up, Ui::ContactMs - 5);
    menu.press(Button::Ok, Ui::ContactMs); // Contact is lost before the question is answered
    REQUEST(None, menu);
    TEST_ASSERT_TRUE(menu.heater(Ui::ContactMs) == Heater::Unknown);
}

void test_state_change_cancels_question() {
    Ui menu;
    status(menu, Heater::Off, 0);
    menu.press(Button::Ok, 10);
    menu.press(Button::Up, 20);
    status(menu, Heater::Starting, 30); // Started from the panel
    SCREEN(Status, menu);
    REQUEST(None, menu);
}

void test_no_reaction() {
    Ui menu;
    status(menu, Heater::Off, 0);
    menu.press(Button::Ok, 10);
    menu.press(Button::Up, 10);
    menu.press(Button::Ok, 10);
    REQUEST(Start, menu);
    status(menu, Heater::Off, 10 + Ui::ReactionMs - 1);
    SCREEN(Waiting, menu);
    status(menu, Heater::Off, 10 + Ui::ReactionMs);
    SCREEN(Message, menu);
    TEST_ASSERT_TRUE(menu.message() == Message::NoReaction);
    REQUEST(None, menu); // No automatic retry
}

void test_rejected() {
    Ui menu;
    status(menu, Heater::Off, 0);
    menu.reject(5); // No command on its way
    SCREEN(Status, menu);
    menu.press(Button::Ok, 10);
    menu.press(Button::Up, 10);
    menu.press(Button::Ok, 10);
    menu.reject(20);
    SCREEN(Message, menu);
    TEST_ASSERT_TRUE(menu.message() == Message::Rejected);
}

void test_sleep_and_wake() {
    Ui menu;
    status(menu, Heater::Off, 0);
    status(menu, Heater::Off, Ui::SleepMs);
    SCREEN(Asleep, menu);
    menu.press(Button::Ok, Ui::SleepMs + 10); // Only turns on
    SCREEN(Status, menu);
    status(menu, Heater::Off, 2 * Ui::SleepMs + 10);
    SCREEN(Asleep, menu);
    status(menu, Heater::Fault, 2 * Ui::SleepMs + 20); // A fault wakes the display
    SCREEN(Message, menu);
}

void test_pages_and_clock_wrap() {
    Ui menu;
    const uint32_t late = 0xFFFFFFF0u;
    menu.press(Button::Up, late);
    menu.press(Button::Ok, late);
    status(menu, Heater::Off, late);
    menu.press(Button::Up, late);
    SCREEN(Status, menu);
    menu.press(Button::Down, 5);
    SCREEN(Values, menu);
    TEST_ASSERT_TRUE(menu.contact(100));
}

// The remote asks rarely when it is asleep, so contact comes and goes. A fault turns the display on once.
void test_same_fault_does_not_wake_again() {
    Ui ui;
    Status fault;
    fault.received = true;
    fault.heater = Heater::Fault;
    unsigned wakes = 0;
    bool asleep = false;
    for (uint32_t now = 0; now < 1200000; now += 100) {
        if (now % 60000 == 0) {
            fault.receivedMs = now;
            ui.setStatus(fault);
        }
        ui.update(now);
        const bool sleeping = ui.screen() == Screen::Asleep;
        wakes += asleep && !sleeping;
        asleep = sleeping;
    }
    TEST_ASSERT_TRUE(asleep);
    TEST_ASSERT_EQUAL(0, wakes);
    fault.heater = Heater::Off; // Fixed on site, and then a new fault
    fault.receivedMs = 1200000;
    ui.setStatus(fault);
    ui.update(1200000);
    fault.heater = Heater::Fault;
    fault.receivedMs = 1260000;
    ui.setStatus(fault);
    ui.update(1260000);
    TEST_ASSERT_TRUE(ui.screen() == Screen::Message);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_start_needs_yes);
    RUN_TEST(test_stop);
    RUN_TEST(test_no_command_when_state_does_not_allow_it);
    RUN_TEST(test_old_status_is_unknown);
    RUN_TEST(test_state_change_cancels_question);
    RUN_TEST(test_no_reaction);
    RUN_TEST(test_rejected);
    RUN_TEST(test_sleep_and_wake);
    RUN_TEST(test_pages_and_clock_wrap);
    RUN_TEST(test_same_fault_does_not_wake_again);
    return UNITY_END();
}
