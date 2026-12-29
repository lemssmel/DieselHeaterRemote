// Tests our own link between two boards. LINK_HEATER=0 is the remote, which asks every two seconds,
// and LINK_HEATER=1 answers as a pretend heater. The original remote's codes are not included, so a
// real heater cannot be started.
#include <Arduino.h>
#include <SPI.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "cc1101.hpp"
#include "demo_heater.hpp"
#include "link.hpp"
#include "random_source.hpp"
#include "remote_pins.hpp" // The radio has the same pins in both units.
#if __has_include("link_key.hpp")
#include "link_key.hpp"
#else
#include "link_key.example.hpp"
#endif

namespace {
constexpr Cc1101::Power Power = Cc1101::Power::Minus10dBm;
const char *const States[] = {"unknown", "off", "starting", "running", "cooling", "fault"};

Cc1101 radio(SPI, PinRadioCs, PinSpiMiso, PinRadioData);
RandomSource randomSource;
bool radioFound = false;

bool receive(radiolink::Packet &packet, int &dbm) { return radio.receivePacket(packet.data, packet.size, dbm); }

bool prepare(const char *name) {
    Serial.begin(115200);
    randomSource.begin();
    SPI.begin(PinSpiSck, PinSpiMiso, PinSpiMosi, -1);
    radioFound = radio.beginLink(Power);
    delay(1000); // Time for the computer to open the serial port.
    Serial.printf("DieselHeaterRemote linktest, %s. CC1101 %s, key %s.\n", name,
                  radioFound ? "found" : "NOT found", LinkKey.valid() ? "present" : "MISSING");
    return radioFound && LinkKey.valid();
}
} // namespace

#if LINK_HEATER

namespace {
radiolink::Heater base(LinkKey);
DemoHeater heater;
bool working = false;
}

void setup() { working = prepare("heater unit"); }

void loop() {
    static unsigned answers = 0;
    const uint32_t now = millis();
    const model::Status status = heater.status(now);
    radiolink::Packet question, answer;
    model::Request execute;
    int dbm = 0;
    if (working && receive(question, dbm) &&
        base.receive(question, status, true, now, randomSource.next(), answer, execute)) {
        const bool sent = radio.sendPacket(answer.data, answer.size);
        heater.request(execute, now);
        Serial.printf("Answer %u %s, received at %d dBm, pretend heater %s%s\n", ++answers, sent ? "sent" : "NOT SENT",
                      dbm, States[int(status.heater)],
                      execute == model::Request::Start ? ", START" : execute == model::Request::Stop ? ", STOP" : "");
    }
    delay(1);
}

#else

namespace {
U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(U8G2_R0, U8X8_PIN_NONE, PinDisplayScl, PinDisplaySda);
radiolink::Remote remote(LinkKey);
bool working = false;
unsigned sent = 0, answered = 0;
int strength = 0;
const char *command = "OK = start/stop";

void draw(uint32_t now) {
    char line[24];
    display.clearBuffer();
    display.setFont(u8g2_font_6x10_tf);
    display.drawStr(0, 8, "Link test");
    display.drawHLine(0, 11, 128);
    if (!working) {
        display.drawStr(0, 30, radioFound ? "The key is missing" : "CC1101 not found");
    } else {
        snprintf(line, sizeof line, "Answers %u of %u", answered, sent);
        display.drawStr(0, 24, line);
        if (answered) snprintf(line, sizeof line, "%d dBm, %lu s ago", strength,
                               (unsigned long)((now - remote.status().receivedMs) / 1000));
        else snprintf(line, sizeof line, "No contact yet");
        display.drawStr(0, 36, line);
        snprintf(line, sizeof line, "Pretend: %s", States[int(remote.status().heater)]);
        display.drawStr(0, 48, line);
        display.drawStr(0, 60, command);
    }
    display.sendBuffer();
}

bool okPressed(uint32_t now) {
    static bool down = true; // Must be seen released first.
    static uint32_t changed = 0;
    const bool state = digitalRead(PinButtonOk) == LOW;
    if (state == down || now - changed < 30) return false;
    down = state;
    changed = now;
    return down;
}
} // namespace

void setup() {
    pinMode(PinButtonOk, INPUT_PULLUP);
    display.begin();
    working = prepare("remote");
}

void loop() {
    static uint32_t lastDraw = 0;
    uint32_t now = millis();
    radiolink::Packet packet;
    if (working) {
        int dbm = 0;
        if (receive(packet, dbm)) {
            const uint32_t before = remote.status().receivedMs;
            const bool first = !remote.status().received;
            remote.receive(packet, now);
            if (first ? remote.status().received : remote.status().receivedMs != before) {
                ++answered;
                strength = dbm;
                Serial.printf("Answer %u of %u, %d dBm, pretend heater %s\n", answered, sent, dbm,
                              States[int(remote.status().heater)]);
            }
        }
        switch (remote.takeResult()) {
        case radiolink::Result::None: break;
        case radiolink::Result::Accepted: command = "Accepted"; Serial.println(command); break;
        case radiolink::Result::Rejected: command = "Rejected"; Serial.println(command); break;
        case radiolink::Result::NoAnswer: command = "No answer"; Serial.println(command); break;
        }
        if (okPressed(now)) {
            const model::Request request = model::allowed(remote.status().heater);
            command = remote.command(request, now) ? "Sending..." : "Not possible now";
        }
        if (remote.transmit(now, randomSource.next(), packet)) {
            ++sent;
            if (!radio.sendPacket(packet.data, packet.size)) Serial.println("NOT SENT");
            return; // The answer comes soon. Do not draw now.
        }
    }
    if (now - lastDraw >= 250) {
        lastDraw = now;
        draw(now);
    }
    delay(1);
}

#endif
