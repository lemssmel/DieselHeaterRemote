#pragma once
#include <cmath>
#include <cstdint>

#include "convert.hpp"

// The heater unit's sensors: INA226, MAX6675 and DS18B20. NAN means that the sensor does not answer.
namespace sensors {

struct Reading {
    float amps = NAN, volts = NAN, exhaustC = NAN, airC = NAN;
    convert::Thermocouple thermocouple = convert::Thermocouple::NoReply;
};

void begin();   // Starts SPI and I2C. The radio's CS is set high.
Reading read(); // At most twice a second. Takes some tens of milliseconds.

} // namespace sensors
