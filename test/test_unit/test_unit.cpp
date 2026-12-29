#include "fake_heater.hpp"
#include "unit.hpp"
#include <initializer_list>
#include <unity.h>

using State = model::Heater;
using Fake = FakeHeater::State;
using model::Request;

void setUp() {}
void tearDown() {}

struct Rig {
    FakeHeater heater;
    unit::Unit unit;
    uint32_t now = 0;
    unsigned presses = 0, wakes = 0; // ON/OFF and M sent by the unit
    bool sensors = true;

    void step() {
        now += 100;
        heater.advance(now);
        unit::Sample s;
        if (sensors) {
            s.amps = heater.amps();
            s.exhaustC = heater.exhaustC;
        }
        switch (unit.update(s, now)) {
        case unit::Button::None: break;
        case unit::Button::M: ++wakes; heater.pressM(now); break;
        case unit::Button::OnOff: ++presses; heater.press(now); break;
        }
    }
    void panel() { // Someone starts or stops the heater on site
        heater.pressM(now);
        heater.press(now);
    }
    void run(uint32_t seconds) { for (uint32_t i = 0; i < seconds * 10; ++i) step(); }
    bool until(State state, uint32_t seconds) {
        for (uint32_t i = 0; i < seconds * 10 && unit.state() != state; ++i) step();
        return unit.state() == state;
    }
    void running() {
        TEST_ASSERT_TRUE(until(State::Off, 10));
        TEST_ASSERT_TRUE(unit.request(Request::Start, now));
        TEST_ASSERT_TRUE(until(State::Running, 90));
        run(60);
        presses = wakes = 0;
    }
};
#define STATE(expected, rig) TEST_ASSERT_TRUE((rig).unit.state() == State::expected)
#define ACTUAL(expected, rig) TEST_ASSERT_TRUE((rig).heater.state() == Fake::expected)

void test_full_cycle() {
    for (bool glow : {true, false}) {
        Rig r;
        r.heater.shutdownGlow = glow;
        STATE(Unknown, r);
        TEST_ASSERT_FALSE(r.unit.request(Request::Start, 0));
        TEST_ASSERT_TRUE(r.until(State::Off, 10));
        TEST_ASSERT_FALSE(r.unit.request(Request::Stop, r.now));
        TEST_ASSERT_TRUE(r.unit.request(Request::Start, r.now));
        TEST_ASSERT_FALSE(r.unit.request(Request::Start, r.now)); // Busy
        TEST_ASSERT_TRUE(r.until(State::Starting, 15));
        TEST_ASSERT_EQUAL(1, r.presses);
        TEST_ASSERT_EQUAL(1, r.wakes);
        TEST_ASSERT_TRUE(r.until(State::Running, 60));
        r.run(120);
        STATE(Running, r);
        TEST_ASSERT_EQUAL(1, r.presses);

        TEST_ASSERT_TRUE(r.unit.request(Request::Stop, r.now));
        TEST_ASSERT_TRUE(r.until(State::Cooling, 15));
        ACTUAL(Cooling, r);
        TEST_ASSERT_EQUAL(2, r.presses);
        TEST_ASSERT_TRUE(r.until(State::Off, 300));
        ACTUAL(Off, r);
        r.run(300);
        STATE(Off, r);
        TEST_ASSERT_EQUAL(2, r.presses);
    }
}

// One ON/OFF is enough whether the screen is on, off or goes off at the worst moment.
void test_screen_on_or_off() {
    for (uint32_t before : {0u, 5u, 290u, 298u, 299u, 300u, 301u, 400u}) { // Seconds since the screen was turned on
        Rig r;
        r.until(State::Off, 10);
        r.heater.pressM(r.now);
        r.run(before);
        TEST_ASSERT_TRUE(r.unit.request(Request::Start, r.now));
        r.run(100);
        ACTUAL(Running, r);
        STATE(Running, r);
        TEST_ASSERT_EQUAL(1, r.presses);

        r.run(400);
        r.heater.pressM(r.now);
        r.run(before);
        TEST_ASSERT_TRUE(r.unit.request(Request::Stop, r.now));
        r.run(30);
        ACTUAL(Cooling, r);
        STATE(Cooling, r);
        TEST_ASSERT_EQUAL(2, r.presses);
    }
}

// M is lost: ON/OFF only turns on the screen, and the next attempt works.
void test_lost_wake() {
    Rig r;
    r.until(State::Off, 10);
    r.heater.deaf = true;
    r.unit.request(Request::Start, r.now);
    r.step();
    TEST_ASSERT_EQUAL(1, r.wakes);
    r.heater.deaf = false;
    r.run(60);
    TEST_ASSERT_EQUAL(1, r.presses);
    ACTUAL(Off, r);
    STATE(Off, r);
    TEST_ASSERT_TRUE(r.unit.request(Request::Start, r.now));
    r.run(100);
    ACTUAL(Running, r);
    TEST_ASSERT_EQUAL(2, r.presses);
}

// Someone starts the heater on site between M and ON/OFF. It must not be turned off again.
void test_started_on_site_at_the_same_time() {
    Rig r;
    r.until(State::Off, 10);
    r.unit.request(Request::Start, r.now);
    r.run(1);
    r.panel();
    r.run(100);
    ACTUAL(Running, r);
    TEST_ASSERT_EQUAL(0, r.presses);
}

void test_heater_does_not_hear() {
    Rig r;
    r.until(State::Off, 10);
    r.heater.deaf = true;
    TEST_ASSERT_TRUE(r.unit.request(Request::Start, r.now));
    r.run(18);
    TEST_ASSERT_FALSE(r.unit.ready());
    r.run(300);
    TEST_ASSERT_EQUAL(1, r.presses); // Never more on its own
    TEST_ASSERT_TRUE(r.unit.ready());
    STATE(Off, r);
}

void test_failed_start() {
    Rig r;
    r.heater.lights = false;
    r.until(State::Off, 10);
    r.unit.request(Request::Start, r.now);
    TEST_ASSERT_TRUE(r.until(State::Fault, 120));
    r.run(60);
    STATE(Fault, r);
    TEST_ASSERT_FALSE(r.unit.request(Request::Start, r.now));
    r.heater.lights = true;
    r.panel(); // Started on site
    TEST_ASSERT_TRUE(r.until(State::Running, 90));
}

// The command is given at the very moment the last one is finished.
void test_stop_during_start() {
    Rig r;
    r.until(State::Off, 10);
    r.unit.request(Request::Start, r.now);
    r.until(State::Starting, 15);
    while (!r.unit.ready()) r.step();
    STATE(Starting, r);
    TEST_ASSERT_TRUE(r.unit.request(Request::Stop, r.now));
    r.run(60);
    ACTUAL(Off, r);
    STATE(Off, r); // Not a fault
}

void test_used_from_the_panel() {
    Rig r;
    r.until(State::Off, 10);
    r.panel();
    TEST_ASSERT_TRUE(r.until(State::Starting, 5));
    TEST_ASSERT_TRUE(r.until(State::Running, 90));
    r.run(60);
    r.panel();
    TEST_ASSERT_TRUE(r.until(State::Cooling, 60));
    TEST_ASSERT_TRUE(r.until(State::Off, 300));
    TEST_ASSERT_EQUAL(0, r.presses);
}

void test_unit_restarts_while_heater_works() {
    Rig r;
    r.running();
    r.unit = unit::Unit();
    r.run(5);
    STATE(Unknown, r);
    TEST_ASSERT_TRUE(r.until(State::Running, 40));
    r.panel();
    r.unit = unit::Unit();
    TEST_ASSERT_TRUE(r.until(State::Cooling, 40));
}

void test_missing_sensor() {
    Rig r;
    r.running();
    r.sensors = false;
    r.run(4);
    STATE(Running, r); // A short interruption is harmless
    r.run(2);
    STATE(Unknown, r);
    TEST_ASSERT_FALSE(r.unit.request(Request::Stop, r.now));
    r.sensors = true;
    TEST_ASSERT_TRUE(r.until(State::Running, 40));

    TEST_ASSERT_TRUE(r.unit.request(Request::Stop, r.now)); // Lost in the middle of a command
    r.step();
    r.sensors = false;
    r.run(60);
    TEST_ASSERT_EQUAL(1, r.wakes);
    TEST_ASSERT_EQUAL(0, r.presses);
}

void test_power_lost_when_hot() {
    Rig r;
    r.running();
    unit::Sample s;
    s.amps = 0;
    s.exhaustC = 170;
    for (int i = 0; i < 60; ++i) r.unit.update(s, r.now += 100);
    STATE(Fault, r);
}

// The current sensor has come loose and always shows 0. A start would turn off a running heater.
void test_hot_without_current_is_a_fault() {
    Rig r;
    r.until(State::Off, 10);
    r.panel();
    for (int i = 0; i < 900; ++i) {
        r.now += 100;
        r.heater.advance(r.now);
        unit::Sample s;
        s.amps = 0;
        s.exhaustC = r.heater.exhaustC;
        r.unit.update(s, r.now);
    }
    ACTUAL(Running, r);
    STATE(Fault, r);
    TEST_ASSERT_FALSE(r.unit.request(Request::Start, r.now));
}

void test_lower_power_is_still_running() {
    Rig r;
    r.running();
    unit::Sample s;
    s.amps = 1.0f;
    for (float c = 180; c > 105; c -= 0.1f) {
        s.exhaustC = c;
        r.unit.update(s, r.now += 100);
    }
    STATE(Running, r);
}

constexpr uint32_t TwoHours = 2 * 60 * 60; // Seconds

void test_lost_contact_stops_after_two_hours() {
    for (uint32_t start : {0u, 0xFFFFFFFFu - 3600000u}) { // Also when the clock wraps
        Rig r;
        r.now = start;
        r.heater.advance(start);
        r.running();
        r.unit.contact(r.now);
        r.run(TwoHours - 5);
        STATE(Running, r);
        TEST_ASSERT_EQUAL(0, r.presses);
        r.run(30);
        ACTUAL(Cooling, r); // Normal shutdown with cooling
        TEST_ASSERT_EQUAL(1, r.presses);
        TEST_ASSERT_TRUE(r.until(State::Off, 300));
        r.run(TwoHours);
        ACTUAL(Off, r);
        TEST_ASSERT_EQUAL(1, r.presses);
    }
}

void test_contact_restarts_the_two_hours() {
    Rig r;
    r.running();
    r.run(TwoHours - 600);
    r.unit.contact(r.now);
    r.run(TwoHours - 5);
    STATE(Running, r);
    TEST_ASSERT_EQUAL(0, r.presses);
}

void test_panel_start_is_left_alone() {
    Rig r;
    r.running(); // The first run is started with the remote
    r.unit.request(Request::Stop, r.now);
    r.run(300);
    ACTUAL(Off, r);
    r.presses = 0;
    r.panel();
    TEST_ASSERT_TRUE(r.until(State::Running, 90));
    r.run(2 * TwoHours);
    ACTUAL(Running, r);
    TEST_ASSERT_EQUAL(0, r.presses);
}

void test_lost_contact_stop_is_retried() {
    Rig r;
    r.running();
    r.unit.contact(r.now);
    r.heater.deaf = true;
    r.run(TwoHours + 60);
    TEST_ASSERT_EQUAL(1, r.presses);
    ACTUAL(Running, r);
    r.heater.deaf = false;
    r.run(500);
    TEST_ASSERT_EQUAL(1, r.presses); // Waits ten minutes
    r.run(70);
    TEST_ASSERT_EQUAL(2, r.presses);
    ACTUAL(Cooling, r);
    TEST_ASSERT_TRUE(r.until(State::Off, 300));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_full_cycle);
    RUN_TEST(test_screen_on_or_off);
    RUN_TEST(test_lost_wake);
    RUN_TEST(test_started_on_site_at_the_same_time);
    RUN_TEST(test_heater_does_not_hear);
    RUN_TEST(test_failed_start);
    RUN_TEST(test_stop_during_start);
    RUN_TEST(test_used_from_the_panel);
    RUN_TEST(test_unit_restarts_while_heater_works);
    RUN_TEST(test_missing_sensor);
    RUN_TEST(test_power_lost_when_hot);
    RUN_TEST(test_hot_without_current_is_a_fault);
    RUN_TEST(test_lower_power_is_still_running);
    RUN_TEST(test_lost_contact_stops_after_two_hours);
    RUN_TEST(test_contact_restarts_the_two_hours);
    RUN_TEST(test_panel_start_is_left_alone);
    RUN_TEST(test_lost_contact_stop_is_retried);
    return UNITY_END();
}
