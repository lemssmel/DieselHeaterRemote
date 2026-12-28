#pragma once
// Värmarenhetens pinnar (ESP32-C3 SuperMini). Se README.
constexpr int PinI2cSda = 0;
constexpr int PinI2cScl = 1;
constexpr int PinThermocoupleCs = 3;
constexpr int PinSpiSck = 4;
constexpr int PinSpiMiso = 5;
constexpr int PinSpiMosi = 6;
constexpr int PinRadioCs = 7;
constexpr int PinRadioData = 10; // GDO0
constexpr int PinOneWire = 21;
constexpr int PinHeaterData = 20; // Bara mottagning, via spänningsdelare. Inte 21, som sänder vid uppstart.
