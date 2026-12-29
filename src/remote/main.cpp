// The remote's display and buttons. The radio is not included yet: the heater is simulated and
// nothing is transmitted. The display is also shown in the serial monitor, where the arrow keys and
// Enter (or u, n and o) work as the buttons. It works without a display and buttons connected.
#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <cstring>

#include "demo_heater.hpp"
#include "remote_pins.hpp"
#include "screen.hpp"
#include "terminal_image.hpp"
#include "ui.hpp"

namespace {
constexpr uint32_t DebounceMs = 30;
constexpr uint32_t DrawMs = 100;
constexpr uint32_t TerminalMs = 2000; // Redraw even without changes, for a monitor opened later.
constexpr size_t TerminalBuffer = 16384; // Holds the largest image.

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

bool largeImage = false;
bool terminalChanged = true;

void readTerminal(char c, uint32_t now) {
    static char previous = 0, beforePrevious = 0;
    const bool arrow = beforePrevious == 27 && previous == '[';
    if (c == 'u' || (arrow && c == 'A')) menu.press(ui::Button::Up, now);
    if (c == 'n' || (arrow && c == 'B')) menu.press(ui::Button::Down, now);
    // The serial monitor sends both \r and \n for Enter.
    if (c == 'o' || c == ' ' || c == '\r' || (c == '\n' && previous != '\r')) menu.press(ui::Button::Ok, now);
    if (c == 'v') {
        largeImage = !largeImage;
        terminalChanged = true;
    }
    beforePrevious = previous;
    previous = c;
}

// Skipped while the USB buffer is full, so that the buttons work without a monitor.
void drawTerminal(bool asleep, uint32_t now) {
    static uint8_t shown[1024];
    static bool shownAsleep = false;
    static uint32_t lastSent = 0;
    const uint8_t *buffer = display.getBufferPtr();
    if (asleep != shownAsleep || (!asleep && memcmp(shown, buffer, sizeof shown) != 0)) terminalChanged = true;
    if (!terminalChanged && now - lastSent < TerminalMs) return;

    std::string out = asleep ? "\x1b[HThe display is off. Press a button to turn it on.\x1b[K\r\n"
                             : terminalImage(display.getU8g2(), largeImage);
    out += "\x1b[K\r\nESP32 demo, simulated heater. Nothing is transmitted.\x1b[K\r\n"
           "Arrow up/down and Enter = the buttons   v = size\x1b[K\x1b[J";
    if (size_t(Serial.availableForWrite()) < out.size()) return;
    Serial.write(reinterpret_cast<const uint8_t *>(out.data()), out.size());
    memcpy(shown, buffer, sizeof shown);
    shownAsleep = asleep;
    terminalChanged = false;
    lastSent = now;
}

void readKeys(uint32_t now) {
    for (Key &key : keys) {
        const bool down = digitalRead(key.pin) == LOW;
        if (down == key.down || now - key.changed < DebounceMs) continue;
        key.down = down;
        key.changed = now;
        if (down) menu.press(key.button, now);
    }
    while (Serial.available()) readTerminal(char(Serial.read()), now);
}

// Rough estimate from the voltage. Below 2.5 V there is no battery on the measuring pin.
int batteryPercent() {
    const int millivolts = 2 * int(analogReadMilliVolts(PinBattery));
    if (millivolts < 2500) return -1;
    return constrain((millivolts - 3300) * 100 / (4150 - 3300), 0, 100);
}
} // namespace

void setup() {
    Serial.setTxBufferSize(TerminalBuffer);
    Serial.begin(115200);
    for (const Key &key : keys) pinMode(key.pin, INPUT_PULLUP);
    display.begin();
    Serial.println("DieselHeaterRemote remote, demo mode");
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
        drawTerminal(sleep, now);
    }
    delay(5);
}
