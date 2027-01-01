// The remote. It asks the heater unit for its status and sends it start and stop. With DEMO=1 the
// heater is simulated and nothing is transmitted.
//
// The display is also shown in the serial monitor, where the arrow keys and Enter (or u, n and o)
// work as the buttons. It works without a display and buttons connected.
#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>
#include <cstring>
#include <driver/gpio.h>
#include <esp_sleep.h>

#include "remote_pins.hpp"
#include "screen.hpp"
#include "terminal_image.hpp"
#include "ui.hpp"
#if DEMO
#include "demo_heater.hpp"
#else
#include <SPI.h>

#include "cc1101.hpp"
#include "link.hpp"
#include "random_source.hpp"
#if __has_include("link_key.hpp")
#include "link_key.hpp"
#else
#include "link_key.example.hpp"
#endif
#endif

namespace {
constexpr uint32_t DebounceMs = 30;
constexpr uint32_t DrawMs = 100;
constexpr uint32_t TerminalMs = 2000; // Redraw even without changes, for a monitor opened later.
constexpr size_t TerminalBuffer = 16384; // Holds the largest image.

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE, PinDisplayScl, PinDisplaySda);
ui::Ui menu;

// Where the status comes from and the commands go.
#if DEMO

class Source {
public:
    void begin() {}
    const char *problem() const { return nullptr; }
    void update(bool, uint32_t now) {
        menu.setStatus(heater_.status(now));
        heater_.request(menu.takeRequest(), now);
    }
    uint32_t restMs(uint32_t) const { return 0; }
    void describe(char *text, size_t size) const {
        snprintf(text, size, "ESP32 demo, simulated heater. Nothing is transmitted.");
    }

private:
    DemoHeater heater_;
} source;

#else

class Source {
public:
    void begin() {
        random_.begin();
        SPI.begin(PinSpiSck, PinSpiMiso, PinSpiMosi, -1);
        found_ = radio_.beginLink();
    }
    const char *problem() const {
        return !LinkKey.valid() ? "Link key missing" : !found_ ? "CC1101 not found" : nullptr;
    }
    void update(bool asleep, uint32_t now) {
        if (problem()) return;
        const model::Request request = menu.takeRequest();
        if (request != model::Request::None && !remote_.command(request, now)) menu.reject(now);

        radiolink::Packet packet;
        int dbm = 0;
        if (listening_ && radio_.receivePacket(packet.data, packet.size, dbm)) {
            const model::Status before = remote_.status();
            remote_.receive(packet, now);
            if (remote_.status().received && (!before.received || remote_.status().receivedMs != before.receivedMs)) {
                ++answers_;
                dbm_ = dbm;
                answered_ = true;
                unanswered_ = 0;
            }
        }
        if (remote_.takeResult() == radiolink::Result::Rejected) menu.reject(now);
        menu.setStatus(remote_.status());

        // Rarely while the display is off, but often enough for a new fault to be noticed.
        remote_.pollEvery(asleep ? AsleepPollMs : radiolink::Remote::PollMs);
        if (remote_.transmit(now, random_.next(), packet)) {
            ++questions_;
            // The chip loses its settings if the voltage dips. Set it up again now and then.
            // It is also needed after it has been powered down.
            if (++unanswered_ % 5 == 0 || !listening_) radio_.beginLink();
            answered_ = false;
            sentAt_ = now;
            listening_ = radio_.sendPacket(packet.data, packet.size) || radio_.beginLink();
        } else if (asleep && listening_ && (answered_ || now - sentAt_ >= AnswerMs)) {
            radio_.powerDown();
            listening_ = false;
        }
    }
    // How long there is nothing to do while the display is off. 0 if the radio is in use.
    uint32_t restMs(uint32_t now) const {
        if (problem()) return AsleepPollMs;
        const uint32_t since = now - sentAt_;
        return listening_ || since >= AsleepPollMs ? 0 : AsleepPollMs - since;
    }
    void describe(char *text, size_t size) const {
        if (problem()) snprintf(text, size, "PROBLEM: %s", problem());
        else if (!answers_) snprintf(text, size, "Radio: no answer yet to %u questions", questions_);
        else snprintf(text, size, "Radio: %u answers to %u questions, %d dBm", answers_, questions_, dbm_);
    }

private:
    static constexpr uint32_t AsleepPollMs = 60000;
    static constexpr uint32_t AnswerMs = 500; // No answer comes later than this.

    Cc1101 radio_{SPI, PinRadioCs, PinSpiMiso, PinRadioData};
    RandomSource random_;
    radiolink::Remote remote_{LinkKey};
    bool found_ = false, listening_ = true, answered_ = false;
    uint32_t sentAt_ = 0;
    unsigned questions_ = 0, answers_ = 0, unanswered_ = 0;
    int dbm_ = 0;
} source;

#endif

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
    char description[80];
    source.describe(description, sizeof description);
    out += "\x1b[K\r\n" + std::string(description) + "\x1b[K\r\nArrow up/down and Enter = the buttons   v = size\x1b[K\x1b[J";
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

// Light sleep until it is time to ask again or a button is pressed. Memory and clock are kept.
// Not while a computer is connected, because the serial port would disappear.
void rest(uint32_t now) {
    const uint32_t ms = source.restMs(now);
    if (ms < 20 || Serial.isPlugged()) return;
    for (const Key &key : keys)
        if (key.down || digitalRead(key.pin) == LOW) return;
    esp_sleep_enable_timer_wakeup(uint64_t(ms) * 1000);
    esp_light_sleep_start();
}

void prepareRest() {
    for (const Key &key : keys) gpio_wakeup_enable(gpio_num_t(key.pin), GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    // The pins keep their levels and pull-ups, so that the buttons work and the radio is not disturbed.
    for (const int pin : {PinButtonUp, PinButtonOk, PinButtonDown, PinSpiSck, PinSpiMiso, PinSpiMosi, PinRadioCs,
                          PinRadioData, PinDisplaySda, PinDisplayScl})
        gpio_sleep_sel_dis(gpio_num_t(pin));
}

// Rough estimate from the voltage. Below 2.5 V there is no battery on the measuring pin.
int batteryPercent() {
    const int millivolts = 2 * int(analogReadMilliVolts(PinBattery));
    if (millivolts < 2500) return -1;
    return constrain((millivolts - 3300) * 100 / (4150 - 3300), 0, 100);
}
} // namespace

void setup() {
    setCpuFrequencyMhz(80); // Plenty, and uses less current.
    Serial.setTxBufferSize(TerminalBuffer);
    Serial.begin(115200);
    for (const Key &key : keys) pinMode(key.pin, INPUT_PULLUP);
    source.begin(); // Before the battery is measured
    display.begin();
    prepareRest(); // After the pins have been set up
    Serial.println(DEMO ? "DieselHeaterRemote remote, demo mode" : "DieselHeaterRemote remote");
}

void loop() {
    static uint32_t lastDraw = 0;
    static bool asleep = false;
    const uint32_t now = millis();

    readKeys(now);
    source.update(menu.screen() == ui::Screen::Asleep, now);
    menu.update(now);

    if (now - lastDraw >= DrawMs) {
        lastDraw = now;
        const bool sleep = menu.screen() == ui::Screen::Asleep;
        if (sleep != asleep) display.setPowerSave(sleep);
        asleep = sleep;
        if (!sleep) {
            if (source.problem()) {
                display.clearBuffer();
                display.setFont(u8g2_font_6x10_tf);
                display.drawStr(0, 30, source.problem());
            } else {
                drawScreen(display.getU8g2(), menu, batteryPercent(), DEMO, now);
            }
            display.sendBuffer();
        }
        drawTerminal(sleep, now);
    }
    if (asleep && menu.screen() == ui::Screen::Asleep) rest(millis());
    delay(5);
}
