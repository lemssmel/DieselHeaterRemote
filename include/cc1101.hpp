#pragma once
#include <Arduino.h>
#include <SPI.h>

// CC1101 som OOK-sändare på 433,92 MHz. GDO0 styr bärvågen direkt: hög är på, låg är av.
class Cc1101 {
public:
    // Uteffekt enligt databladet för 433 MHz.
    enum class Power : uint8_t { Minus30dBm = 0x12, Minus10dBm = 0x34, Zero = 0x60, Plus10dBm = 0xC0 };

    Cc1101(SPIClass &spi, int cs, int miso, int gdo0) : spi_(spi), cs_(cs), miso_(miso), gdo0_(gdo0) {}

    // Falskt om kretsen inte svarar. SPI ska redan vara startad.
    bool begin(Power power);
    uint8_t version() const { return version_; }

    bool startTransmit(); // Falskt om sändaren inte startar.
    void carrier(bool on) { digitalWrite(gdo0_, on ? HIGH : LOW); }
    void stop();

private:
    bool select();
    void deselect();
    bool strobe(uint8_t command);
    bool write(uint8_t reg, uint8_t value);
    bool readStatus(uint8_t reg, uint8_t &value);

    SPIClass &spi_;
    int cs_, miso_, gdo0_;
    uint8_t version_ = 0;
};
