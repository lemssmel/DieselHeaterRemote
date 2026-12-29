#pragma once
// The remote's pins (ESP32-C3 SuperMini). See README.
constexpr int PinButtonUp = 0;
constexpr int PinButtonOk = 1;
constexpr int PinButtonDown = 9;
constexpr int PinBattery = 3; // Half the battery voltage, two 100 kOhm
constexpr int PinSpiSck = 4;
constexpr int PinSpiMiso = 5;
constexpr int PinSpiMosi = 6;
constexpr int PinRadioCs = 7;
constexpr int PinRadioData = 10; // GDO0
constexpr int PinDisplaySda = 20;
constexpr int PinDisplayScl = 21;
