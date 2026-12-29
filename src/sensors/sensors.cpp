#include "sensors.hpp"

#include <Arduino.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include <SPI.h>
#include <Wire.h>
#include <driver/gpio.h>

#include "pins.hpp"

namespace {
constexpr uint8_t InaAddress = 0x40;
constexpr uint8_t InaConfig = 0x00, InaShunt = 0x01, InaBus = 0x02, InaManufacturer = 0xFE;
constexpr uint16_t InaManufacturerId = 0x5449;
// Average of 256 samples of 1.1 ms each for current and voltage: a new value every 0.56 s.
constexpr uint16_t InaSettings = 0x4B27;

OneWire oneWire(PinOneWire);
DallasTemperature air(&oneWire);

bool inaWrite(uint8_t reg, uint16_t value) {
    Wire.beginTransmission(InaAddress);
    Wire.write(reg);
    Wire.write(uint8_t(value >> 8));
    Wire.write(uint8_t(value));
    return Wire.endTransmission() == 0;
}

bool inaRead(uint8_t reg, uint16_t &value) {
    Wire.beginTransmission(InaAddress);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(InaAddress, uint8_t(2)) != 2) return false;
    value = uint16_t(Wire.read()) << 8;
    value |= uint16_t(Wire.read());
    return true;
}

// Configures the chip if it lacks our settings, even if it was connected later.
// Returns false until a measurement is ready.
bool inaReady() {
    uint16_t id, config;
    if (!inaRead(InaManufacturer, id) || id != InaManufacturerId) return false;
    if (!inaRead(InaConfig, config)) return false;
    if (config == InaSettings) return true;
    inaWrite(InaConfig, InaSettings);
    return false;
}

uint16_t readThermocouple() {
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(PinThermocoupleCs, LOW);
    delayMicroseconds(1);
    const uint16_t raw = SPI.transfer16(0);
    digitalWrite(PinThermocoupleCs, HIGH);
    SPI.endTransaction();
    return raw;
}

void findAir() {
    air.begin();
    air.setWaitForConversion(false);
}
} // namespace

namespace sensors {

void begin() {
    // The radio and the thermocouple share SPI. Both must stay quiet until they are used.
    pinMode(PinRadioCs, OUTPUT);
    digitalWrite(PinRadioCs, HIGH);
    pinMode(PinThermocoupleCs, OUTPUT);
    digitalWrite(PinThermocoupleCs, HIGH);
    SPI.begin(PinSpiSck, PinSpiMiso, PinSpiMosi, -1);
    // A board that does not answer then reads as ones and not as 0 degrees.
    gpio_pullup_en(gpio_num_t(PinSpiMiso));

    Wire.begin(PinI2cSda, PinI2cScl, 100000);
    inaReady();
    findAir();
    air.requestTemperatures();
}

Reading read() {
    Reading r;
    uint16_t shunt = 0, bus = 0;
    if (inaReady() && inaRead(InaShunt, shunt) && inaRead(InaBus, bus)) {
        r.amps = convert::current(int16_t(shunt));
        r.volts = convert::busVoltage(bus);
    }
    const uint16_t raw = readThermocouple();
    r.thermocouple = convert::thermocoupleStatus(raw);
    if (r.thermocouple == convert::Thermocouple::Ok) r.exhaustC = convert::thermocoupleCelsius(raw);

    // A measurement takes 0.75 s. Reads the last one and starts the next.
    static uint32_t startedAt = 0;
    static float celsius = NAN;
    if (millis() - startedAt >= 1000) {
        celsius = air.getTempCByIndex(0);
        if (celsius == DEVICE_DISCONNECTED_C) {
            celsius = NAN;
            findAir(); // Look again in case it was connected later.
        } else if (celsius == 85) {
            celsius = NAN; // The value at power-on, before the first measurement
        }
        air.requestTemperatures();
        startedAt = millis();
    }
    r.airC = celsius;
    return r;
}

} // namespace sensors
