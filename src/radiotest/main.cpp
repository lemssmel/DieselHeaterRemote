// Imitates the original remote with a CC1101. Transmission is off at startup and turns off
// again after a minute. Controlled from the serial monitor.
#include <Arduino.h>
#include <SPI.h>

#include "cc1101.hpp"
#include "heater_transmit.hpp"
#include "pins.hpp"
#if __has_include("heater_codes.hpp")
#include "heater_codes.hpp"
#else
#include "heater_codes.example.hpp"
#endif

namespace {
constexpr uint32_t ArmedMs = 60000;
// Low power is enough to measure with an RTL-SDR on the same table.
constexpr Cc1101::Power OutputPower = Cc1101::Power::Minus10dBm;

struct Command {
    char key;
    const char *name;
    uint64_t code;
};
const Command Commands[] = {
    {'o', "ON/OFF", CodeOnOff}, {'m', "M", CodeM}, {'u', "UP", CodeUp}, {'d', "DOWN", CodeDown}};

Cc1101 radio(SPI, PinRadioCs, PinSpiMiso, PinRadioData);
bool radioFound = false;
bool armed = false;
uint32_t armedAt = 0;

void help() {
    Serial.println("t = transmission on/off, r = look for the radio again, h = help");
    Serial.println("o = ON/OFF, m = M, u = UP, d = DOWN");
    Serial.printf("Transmission: %s\n", armed ? "ON" : "off");
}

void findRadio() {
    armed = false;
    radioFound = radio.begin(OutputPower);
    if (radioFound) Serial.printf("CC1101 found, version 0x%02X. Transmission: off\n", radio.version());
    else Serial.println("CC1101 does not answer. Check 3.3 V, GND and the SPI wires.");
}

void send(const Command &command) {
    if (!heater::validCode(command.code)) {
        Serial.printf("%s: the code is missing in include/heater_codes.hpp.\n", command.name);
        return;
    }
    if (!armed) {
        Serial.printf("%s: nothing sent. Turn on transmission with t.\n", command.name);
        return;
    }
    const uint32_t start = micros();
    uint32_t worst = 0;
    if (!transmitPress(radio, command.code, heater::FrameRepeats, worst)) {
        Serial.println("The transmitter did not start.");
        return;
    }
    Serial.printf("%s: %u frames sent in %lu ms, largest timing error %lu us.\n", command.name,
                  heater::FrameRepeats, (unsigned long)((micros() - start) / 1000), (unsigned long)worst);
}
} // namespace

void setup() {
    Serial.begin(115200);
    // The thermocouple shares SPI with the radio and must stay quiet.
    pinMode(PinThermocoupleCs, OUTPUT);
    digitalWrite(PinThermocoupleCs, HIGH);
    pinMode(PinRadioCs, OUTPUT);
    digitalWrite(PinRadioCs, HIGH);
    SPI.begin(PinSpiSck, PinSpiMiso, PinSpiMosi, -1);

    delay(2000); // Time for the computer to open the serial port.
    Serial.println("DieselHeaterRemote radiotest");
    findRadio();
    help();
}

void loop() {
    if (armed && millis() - armedAt >= ArmedMs) {
        armed = false;
        Serial.println("Transmission: off (timed out)");
    }
    if (!Serial.available()) {
        delay(5);
        return;
    }
    const char key = char(tolower(Serial.read()));
    if (key == 't') {
        if (!radioFound) {
            Serial.println("CC1101 has not been found.");
            return;
        }
        armed = !armed;
        armedAt = millis();
        Serial.printf("Transmission: %s\n", armed ? "ON for one minute" : "off");
    } else if (key == 'r') {
        findRadio();
    } else if (key == 'h') {
        help();
    } else {
        for (const Command &command : Commands)
            if (command.key == key) send(command);
    }
}
