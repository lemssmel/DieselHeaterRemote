// Imiterar originalkontrollen med CC1101. Sändningen är avstängd från start och stängs av
// igen efter en minut. Styrs från seriell monitor.
#include <Arduino.h>
#include <SPI.h>

#include "cc1101.hpp"
#include "heater_frame.hpp"
#include "pins.hpp"
#if __has_include("heater_codes.hpp")
#include "heater_codes.hpp"
#else
#include "heater_codes.example.hpp"
#endif

namespace {
constexpr uint32_t ArmedMs = 60000;
// Låg effekt räcker för att mäta med RTL-SDR på samma bord.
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
    Serial.println("t = sändning på/av, r = sök radion igen, h = hjälp");
    Serial.println("o = ON/OFF, m = M, u = UP, d = DOWN");
    Serial.printf("Sändning: %s\n", armed ? "PÅ" : "av");
}

void findRadio() {
    armed = false;
    radioFound = radio.begin(OutputPower);
    if (radioFound) Serial.printf("CC1101 hittad, version 0x%02X. Sändning: av\n", radio.version());
    else Serial.println("CC1101 svarar inte. Kontrollera 3,3 V, GND och SPI-ledningarna.");
}

// Väntar till en bestämd tidpunkt, så att små fel inte läggs ihop.
void waitUntil(uint32_t us) {
    while (int32_t(micros() - us) < 0) {}
}

void send(const Command &command) {
    if (!heater::validCode(command.code)) {
        Serial.printf("%s: koden saknas i include/heater_codes.hpp.\n", command.name);
        return;
    }
    if (!armed) {
        Serial.printf("%s: inget sänt. Slå på sändningen med t.\n", command.name);
        return;
    }
    if (!radio.startTransmit()) {
        Serial.println("Sändaren startade inte.");
        return;
    }
    const uint32_t start = micros();
    uint32_t next = start;
    uint32_t worst = 0;
    for (unsigned repeat = 0; repeat < heater::FrameRepeats; ++repeat) {
        for (size_t bit = 0; bit < heater::FrameBits; ++bit) {
            const heater::Pulse pulse = heater::pulse(command.code, bit);
            radio.carrier(true);
            const uint32_t late = micros() - next;
            if (late > worst) worst = late;
            next += pulse.onUs;
            waitUntil(next);
            radio.carrier(false);
            next += pulse.offUs;
            waitUntil(next);
        }
    }
    radio.stop();
    Serial.printf("%s: %u ramar sända på %lu ms, största tidsfel %lu us.\n", command.name,
                  heater::FrameRepeats, (unsigned long)((micros() - start) / 1000), (unsigned long)worst);
}
} // namespace

void setup() {
    Serial.begin(115200);
    // Termoelementet delar SPI med radion och ska vara tyst.
    pinMode(PinThermocoupleCs, OUTPUT);
    digitalWrite(PinThermocoupleCs, HIGH);
    pinMode(PinRadioCs, OUTPUT);
    digitalWrite(PinRadioCs, HIGH);
    SPI.begin(PinSpiSck, PinSpiMiso, PinSpiMosi, -1);

    delay(2000); // Tid för datorn att öppna serieporten.
    Serial.println("DieselHeaterRemote radiotest");
    findRadio();
    help();
}

void loop() {
    if (armed && millis() - armedAt >= ArmedMs) {
        armed = false;
        Serial.println("Sändning: av (tiden gick ut)");
    }
    if (!Serial.available()) {
        delay(5);
        return;
    }
    const char key = char(tolower(Serial.read()));
    if (key == 't') {
        if (!radioFound) {
            Serial.println("CC1101 är inte hittad.");
            return;
        }
        armed = !armed;
        armedAt = millis();
        Serial.printf("Sändning: %s\n", armed ? "PÅ i en minut" : "av");
    } else if (key == 'r') {
        findRadio();
    } else if (key == 'h') {
        help();
    } else {
        for (const Command &command : Commands)
            if (command.key == key) send(command);
    }
}
