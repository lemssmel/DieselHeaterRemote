#pragma once
// The heater unit's pins (ESP32-C3 SuperMini). See README.
constexpr int PinI2cSda = 0;
constexpr int PinI2cScl = 1;
constexpr int PinThermocoupleCs = 3;
constexpr int PinSpiSck = 4;
constexpr int PinSpiMiso = 5;
constexpr int PinSpiMosi = 6;
constexpr int PinRadioCs = 7;
constexpr int PinRadioData = 10; // GDO0
constexpr int PinOneWire = 21;
constexpr int PinHeaterData = 20; // Receive only, through a voltage divider. Not 21, which transmits at boot.
