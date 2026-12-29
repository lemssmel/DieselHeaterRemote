// Reads the heater unit's sensors once a second and prints them as CSV.
// The program controls nothing. Lines that start with # are messages.
#include <Arduino.h>

#include "sensors.hpp"

namespace {
constexpr uint32_t PeriodMs = 1000;

String field(float value, unsigned decimals) {
    return std::isnan(value) ? String(",") : "," + String(value, decimals);
}
} // namespace

void setup() {
    Serial.begin(115200);
    sensors::begin();
    delay(2000); // Time for the computer to open the serial port.
    Serial.println("# DieselHeaterRemote sensortest. Empty field = the sensor does not answer.");
    Serial.println("time_s,current_a,voltage_v,power_w,exhaust_c,air_c");
}

void loop() {
    static uint32_t next = millis();
    if (int32_t(millis() - next) < 0) return;
    next += PeriodMs;

    const String time(millis() / 1000.0f, 1);
    const sensors::Reading r = sensors::read();
    Serial.println(time + field(r.amps, 3) + field(r.volts, 2) + field(r.amps * r.volts, 1) + field(r.exhaustC, 2) +
                   field(r.airC, 2));

    String notes;
    if (std::isnan(r.amps)) notes += " INA226 does not answer.";
    if (r.thermocouple == convert::Thermocouple::Open) notes += " The thermocouple is not connected.";
    if (r.thermocouple == convert::Thermocouple::NoReply) notes += " MAX6675 does not answer.";
    if (std::isnan(r.airC)) notes += " DS18B20 does not answer.";
    if (notes.length()) Serial.println("#" + notes);
}
