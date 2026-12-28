// The remote's display and buttons. The radio is not included yet: the heater is simulated and
// nothing is transmitted. The buttons also work from the serial monitor: u, n and o.
#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "demo_heater.hpp"
#include "remote_pins.hpp"
#include "screen.hpp"
#include "ui.hpp"

namespace {
constexpr uint32_t DebounceMs = 30;
constexpr uint32_t DrawMs = 100;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE, PinDisplayScl, PinDisplaySda);
ui::Ui menu;
DemoHeater heater;

struct Key {
    int pin;
    ui::Button button;
    bool down;
    uint32_t changed;
};
Key keys[] = {{PinButtonUp, ui::Button::Up, false, 0},
              {PinButtonDown, ui::Button::Down, false, 0},
              {PinButtonOk, ui::Button::Ok, false, 0}};

void readKeys(uint32_t now) {
    for (Key &key : keys) {
        const bool down = digitalRead(key.pin) == LOW;
        if (down == key.down || now - key.changed < DebounceMs) continue;
        key.down = down;
        key.changed = now;
        if (down) menu.press(key.button, now);
    }
    while (Serial.available()) {
        const int c = Serial.read();
        if (c == 'u') menu.press(ui::Button::Up, now);
        if (c == 'n') menu.press(ui::Button::Down, now);
        if (c == 'o') menu.press(ui::Button::Ok, now);
    }
}

// Rough estimate from the voltage. Below 2.5 V there is no battery on the measuring pin.
int batteryPercent() {
    const int millivolts = 2 * int(analogReadMilliVolts(PinBattery));
    if (millivolts < 2500) return -1;
    return constrain((millivolts - 3300) * 100 / (4150 - 3300), 0, 100);
}
} // namespace

void setup() {
    Serial.begin(115200);
    for (const Key &key : keys) pinMode(key.pin, INPUT_PULLUP);
    display.begin();
    Serial.println("DieselHeaterRemote remote, demo mode. u = up, n = down, o = OK");
}

void loop() {
    static uint32_t lastDraw = 0;
    static bool asleep = false;
    const uint32_t now = millis();

    menu.setStatus(heater.status(now));
    readKeys(now);
    menu.update(now);
    heater.request(menu.takeRequest(), now);

    if (now - lastDraw >= DrawMs) {
        lastDraw = now;
        const bool sleep = menu.screen() == ui::Screen::Asleep;
        if (sleep != asleep) display.setPowerSave(sleep);
        asleep = sleep;
        if (!sleep) {
            drawScreen(display.getU8g2(), menu, batteryPercent(), true, now);
            display.sendBuffer();
        }
    }
    delay(5);
}
