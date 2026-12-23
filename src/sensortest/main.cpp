// Läser värmarenhetens sensorer en gång per sekund och skriver ut dem som CSV.
// Programmet styr ingenting. Rader som börjar med # är meddelanden.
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
// Medelvärde av 256 mätningar à 1,1 ms för ström och spänning: ett nytt värde var 0,56 s.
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

// Ställer in kretsen om den saknar våra inställningar, även om den har kopplats in senare.
// Ger false tills det finns en färdig mätning.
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
    // Radion delar SPI med termoelementet och ska vara tyst om den är inkopplad.
    pinMode(PinRadioCs, OUTPUT);
    digitalWrite(PinRadioCs, HIGH);
    pinMode(PinThermocoupleCs, OUTPUT);
    digitalWrite(PinThermocoupleCs, HIGH);
    SPI.begin(PinSpiSck, PinSpiMiso, PinSpiMosi, -1);
    // Ett kort som inte svarar läses då som ettor och inte som 0 grader.
    gpio_pullup_en(gpio_num_t(PinSpiMiso));

    Wire.begin(PinI2cSda, PinI2cScl, 100000);
    inaReady();

    air.begin();
    air.setWaitForConversion(false);
    air.requestTemperatures();

    delay(2000); // Tid för datorn att öppna serieporten.
    Serial.println("# DieselHeaterRemote sensortest. Tomt fält = sensorn svarar inte.");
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
        notes += " INA226 svarar inte.";
    }

    const uint16_t raw = readThermocouple();
    line += ",";
    switch (convert::thermocoupleStatus(raw)) {
    case convert::Thermocouple::Ok: line += String(convert::thermocoupleCelsius(raw), 2); break;
    case convert::Thermocouple::Open: notes += " Termoelementet är inte anslutet."; break;
    case convert::Thermocouple::NoReply: notes += " MAX6675 svarar inte."; break;
    }

    // Läser mätningen som startades förra varvet och startar nästa.
    const float celsius = air.getTempCByIndex(0);
    line += ",";
    if (celsius != DEVICE_DISCONNECTED_C) {
        line += String(celsius, 2);
    } else {
        notes += " DS18B20 svarar inte.";
        air.begin(); // Leta igen om den har kopplats in senare.
        air.setWaitForConversion(false);
    }
    air.requestTemperatures();

    Serial.println(line);
    if (notes.length()) Serial.println("#" + notes);
}
