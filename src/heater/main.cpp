// The heater unit. It works out what the heater is doing from the current and the exhaust temperature,
// answers the remote, and starts and stops the heater by imitating the original remote.
//
// Nothing is sent to the heater without a command from the remote, except that a heater started with
// the remote is stopped after two hours without contact. Without the sensors the state is unknown,
// and all commands are then refused.
//
// Prints a log once a second as CSV. Lines that start with # are messages.
#include <Arduino.h>
#include <SPI.h>
#include <esp_task_wdt.h>

#include "cc1101.hpp"
#include "heater_transmit.hpp"
#include "link.hpp"
#include "pins.hpp"
#include "random_source.hpp"
#include "sensors.hpp"
#include "unit.hpp"
#if __has_include("heater_codes.hpp")
#include "heater_codes.hpp"
#else
#include "heater_codes.example.hpp"
#endif
#if __has_include("link_key.hpp")
#include "link_key.hpp"
#else
#include "link_key.example.hpp"
#endif

namespace {
constexpr uint32_t SensorMs = 500, LogicMs = 100, LogMs = 1000;
constexpr uint32_t QuietRadioMs = 150000; // Two missed questions from a sleeping remote
constexpr uint32_t WatchdogSeconds = 10;
constexpr unsigned Frames = 4; // As a short press on the original remote
// To the heater. The unit sits close to it.
constexpr Cc1101::Power PressPower = Cc1101::Power::Zero;
const char *const States[] = {"unknown", "off", "starting", "running", "cooling", "fault"};

Cc1101 radio(SPI, PinRadioCs, PinSpiMiso, PinRadioData);
RandomSource randomSource;
radiolink::Heater base(LinkKey);
unit::Unit logic;
model::Status status;
bool radioFound = false;
uint32_t heardAt = 0;

bool codesPresent() { return heater::validCode(CodeM) && heater::validCode(CodeOnOff); }

void press(unit::Button button) {
    const bool m = button == unit::Button::M;
    uint32_t worst = 0;
    const bool sent = radio.begin(PressPower) && transmitPress(radio, m ? CodeM : CodeOnOff, Frames, worst);
    radioFound = radio.beginLink();
    Serial.printf("# %s %s\n", m ? "M" : "ON/OFF", sent ? "sent to the heater" : "NOT SENT");
}

void answer(uint32_t now) {
    radiolink::Packet question, reply;
    model::Request execute;
    int dbm = 0;
    if (!radio.receivePacket(question.data, question.size, dbm)) return;
    const bool ready = logic.ready() && codesPresent();
    if (!base.receive(question, status, ready, now, randomSource.next(), reply, execute)) return;
    heardAt = now;
    logic.contact(now);
    if (execute != model::Request::None) {
        const bool accepted = logic.request(execute, now);
        Serial.printf("# %s from the remote, %d dBm%s\n", execute == model::Request::Start ? "Start" : "Stop", dbm,
                      accepted ? "" : ", REFUSED");
    }
    radio.sendPacket(reply.data, reply.size);
}

void field(float value, int decimals) {
    if (std::isnan(value)) Serial.print(",");
    else Serial.printf(",%.*f", decimals, value);
}

void log(uint32_t now) {
    Serial.printf("%.1f", now / 1000.0);
    field(status.amps, 3);
    field(status.volts, 2);
    field(status.exhaustC, 2);
    field(status.airC, 2);
    Serial.printf(",%s,%lu\n", States[int(status.heater)], (unsigned long)((now - heardAt) / 1000));
}
} // namespace

void setup() {
    Serial.begin(115200);
    randomSource.begin();
    sensors::begin();
    radioFound = radio.beginLink();
    delay(1000); // Time for the computer to open the serial port.
    Serial.printf("# DieselHeaterRemote heater unit. CC1101 %s, link key %s, heater codes %s.\n",
                  radioFound ? "found" : "NOT FOUND", LinkKey.valid() ? "present" : "MISSING",
                  codesPresent() ? "present" : "MISSING");
    Serial.println("time_s,current_a,voltage_v,exhaust_c,air_c,state,contact_s");
    heardAt = millis();
    // Restarts the unit if the program hangs. The state is then unknown until it is certain again.
    esp_task_wdt_init(WatchdogSeconds, true);
    esp_task_wdt_add(nullptr);
}

void loop() {
    static uint32_t sensorAt = 0, logicAt = 0, logAt = 0;
    esp_task_wdt_reset();

    uint32_t now = millis();
    if (now - sensorAt >= SensorMs) {
        sensorAt = now;
        const sensors::Reading r = sensors::read();
        status.amps = convert::heaterCurrent(r.amps);
        status.volts = r.volts;
        status.exhaustC = r.exhaustC;
        status.airC = r.airC;
    }

    now = millis();
    if (now - logicAt >= LogicMs) {
        logicAt = now;
        unit::Sample sample;
        sample.amps = status.amps;
        sample.exhaustC = status.exhaustC;
        const unit::Button button = logic.update(sample, now);
        status.heater = logic.state();
        if (button != unit::Button::None) press(button);
    }

    now = millis();
    if (radioFound) answer(now);
    // The chip loses its settings if the voltage dips. Set it up again if nothing is heard.
    if (now - heardAt >= QuietRadioMs) {
        static uint32_t restartedAt = 0;
        if (now - restartedAt >= QuietRadioMs) {
            restartedAt = now;
            radioFound = radio.beginLink();
            if (!radioFound) Serial.println("# CC1101 does not answer.");
        }
    }
    if (now - logAt >= LogMs) {
        logAt = now;
        log(now);
    }
    delay(1);
}
