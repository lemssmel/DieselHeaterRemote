// Reads the heater unit's sensors once a second and prints them as CSV.
// The program controls nothing. Lines that start with # are messages.
#include <Arduino.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include <SPI.h>
#include <Wire.h>
#include <driver/gpio.h>

#include "convert.hpp"
#include "pins.hpp"

namespace {
constexpr uint32_t PeriodMs = 1000;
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
} // namespace

void setup() {
    Serial.begin(115200);
    // The radio shares SPI with the thermocouple and must stay quiet if it is connected.
    pinMode(PinRadioCs, OUTPUT);
    digitalWrite(PinRadioCs, HIGH);
    pinMode(PinThermocoupleCs, OUTPUT);
    digitalWrite(PinThermocoupleCs, HIGH);
    SPI.begin(PinSpiSck, PinSpiMiso, PinSpiMosi, -1);
    // A board that does not answer then reads as ones and not as 0 degrees.
    gpio_pullup_en(gpio_num_t(PinSpiMiso));

    Wire.begin(PinI2cSda, PinI2cScl, 100000);
    inaReady();

    air.begin();
    air.setWaitForConversion(false);
    air.requestTemperatures();

    delay(2000); // Time for the computer to open the serial port.
    Serial.println("# DieselHeaterRemote sensortest. Empty field = the sensor does not answer.");
    Serial.println("time_s,current_a,voltage_v,power_w,exhaust_c,air_c");
}

void loop() {
    static uint32_t next = millis();
    if (int32_t(millis() - next) < 0) return;
    next += PeriodMs;

    String line(millis() / 1000.0f, 1);
    String notes;

    uint16_t shunt = 0, bus = 0;
    if (inaReady() && inaRead(InaShunt, shunt) && inaRead(InaBus, bus)) {
        const float amps = convert::current(int16_t(shunt));
        const float volts = convert::busVoltage(bus);
        line += "," + String(amps, 3) + "," + String(volts, 2) + "," + String(amps * volts, 1);
    } else {
        line += ",,,";
        notes += " INA226 does not answer.";
    }

    const uint16_t raw = readThermocouple();
    line += ",";
    switch (convert::thermocoupleStatus(raw)) {
    case convert::Thermocouple::Ok: line += String(convert::thermocoupleCelsius(raw), 2); break;
    case convert::Thermocouple::Open: notes += " The thermocouple is not connected."; break;
    case convert::Thermocouple::NoReply: notes += " MAX6675 does not answer."; break;
    }

    // Reads the measurement started last time around and starts the next.
    const float celsius = air.getTempCByIndex(0);
    line += ",";
    if (celsius != DEVICE_DISCONNECTED_C) {
        line += String(celsius, 2);
    } else {
        notes += " DS18B20 does not answer.";
        air.begin(); // Look again in case it was connected later.
        air.setWaitForConversion(false);
    }
    air.requestTemperatures();

    Serial.println(line);
    if (notes.length()) Serial.println("#" + notes);
}
