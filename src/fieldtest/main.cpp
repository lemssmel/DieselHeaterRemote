// Imitates the original remote by the heater, without a computer. Uses the remote's display and
// buttons. Nothing is transmitted until OK is held.
#include <Arduino.h>
#include <SPI.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "cc1101.hpp"
#include "field_menu.hpp"
#include "heater_transmit.hpp"
#include "remote_pins.hpp"
#if __has_include("heater_codes.hpp")
#include "heater_codes.hpp"
#else
#include "heater_codes.example.hpp"
#endif

namespace {
constexpr uint32_t DebounceMs = 30;
constexpr uint32_t DrawMs = 50;
constexpr unsigned Frames = 4; // As a short press on the original remote.

const char *const Names[] = {"M", "UP", "DOWN", "ON/OFF"};
const uint64_t Codes[] = {CodeM, CodeUp, CodeDown, CodeOnOff};
constexpr Cc1101::Power Powers[] = {Cc1101::Power::Minus10dBm, Cc1101::Power::Zero, Cc1101::Power::Plus10dBm};
const char *const PowerNames[] = {"-10 dBm", "0 dBm", "+10 dBm"};

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE, PinDisplayScl, PinDisplaySda);
Cc1101 radio(SPI, PinRadioCs, PinSpiMiso, PinRadioData);
FieldMenu menu;
bool radioFound = false;
unsigned sent[4] = {};
char message[24] = "Nothing sent yet";

struct Key {
    int pin;
    bool down;
    uint32_t changed;
    bool update(uint32_t now) { // True when the button has just been pressed.
        const bool state = digitalRead(pin) == LOW;
        if (state == down || now - changed < DebounceMs) return false;
        down = state;
        changed = now;
        return down;
    }
};
// OK counts as held until it has been seen released.
Key up{PinButtonUp, false, 0}, downKey{PinButtonDown, false, 0}, ok{PinButtonOk, true, 0};

void draw(uint32_t now) {
    char line[24];
    display.clearBuffer();
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 8, "Field test");
    const char *power = PowerNames[menu.power()];
    display.drawStr(128 - display.getStrWidth(power), 8, power);
    display.drawHLine(0, 11, 128);
    if (!radioFound) {
        display.drawStr(0, 30, "CC1101 not found.");
        display.drawStr(0, 42, "Check the wires and");
        display.drawStr(0, 54, "restart.");
        display.sendBuffer();
        return;
    }
    const FieldMenu::Item item = menu.selected();
    display.setFont(u8g2_font_helvB14_tf);
    display.drawStr(0, 30, item == FieldMenu::Power ? "Power" : Names[item]);
    display.setFont(u8g2_font_6x10_tf);
    if (item == FieldMenu::Power) {
        display.drawStr(0, 43, "OK = change");
    } else {
        snprintf(line, sizeof line, "Sent %u", sent[item]);
        display.drawStr(128 - display.getStrWidth(line), 28, line);
        display.drawStr(0, 43, item == FieldMenu::OnOff ? "Hold OK 2 s to send" : "Hold OK 1 s to send");
    }
    const uint8_t progress = menu.progress(now);
    if (progress) {
        display.drawFrame(0, 50, 128, 12);
        display.drawBox(2, 52, 124 * progress / 100, 8);
    } else {
        display.drawStr(0, 60, message);
    }
    display.sendBuffer();
}

void send(FieldMenu::Item item) {
    // Started again before each press, in case a wire came loose or the power was changed.
    uint32_t worst = 0;
    if (!heater::validCode(Codes[item])) {
        snprintf(message, sizeof message, "%s: code missing", Names[item]);
    } else if (!radio.begin(Powers[menu.power()]) || !transmitPress(radio, Codes[item], Frames, worst)) {
        snprintf(message, sizeof message, "%s: NOT sent", Names[item]);
    } else {
        ++sent[item];
        snprintf(message, sizeof message, "%s sent", Names[item]);
    }
    Serial.printf("%s, %s, largest timing error %lu us\n", message, PowerNames[menu.power()], (unsigned long)worst);
}
} // namespace

void setup() {
    Serial.begin(115200);
    for (const int pin : {PinButtonUp, PinButtonDown, PinButtonOk}) pinMode(pin, INPUT_PULLUP);
    SPI.begin(PinSpiSck, PinSpiMiso, PinSpiMosi, -1);
    radioFound = radio.begin(Powers[0]);
    display.begin();
    Serial.println(radioFound ? "DieselHeaterRemote fieldtest. CC1101 found, nothing sent."
                              : "DieselHeaterRemote fieldtest. CC1101 does not answer.");
}

void loop() {
    static uint32_t lastDraw = 0;
    const uint32_t now = millis();
    if (up.update(now)) menu.up();
    if (downKey.update(now)) menu.down();
    ok.update(now);
    if (menu.ok(ok.down, now) && radioFound) send(menu.selected());
    if (millis() - lastDraw >= DrawMs) {
        lastDraw = millis();
        draw(lastDraw);
    }
    delay(2);
}
