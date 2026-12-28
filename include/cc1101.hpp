#pragma once
#include <Arduino.h>
#include <SPI.h>

// CC1101 as an OOK transmitter on 433.92 MHz. GDO0 keys the carrier directly: high is on, low is off.
class Cc1101 {
public:
    // Output power from the datasheet, for 433 MHz.
    enum class Power : uint8_t { Minus30dBm = 0x12, Minus10dBm = 0x34, Zero = 0x60, Plus10dBm = 0xC0 };

    Cc1101(SPIClass &spi, int cs, int miso, int gdo0) : spi_(spi), cs_(cs), miso_(miso), gdo0_(gdo0) {}

    // False if the chip does not answer. SPI must already be started.
    bool begin(Power power);
    uint8_t version() const { return version_; }

    bool startTransmit(); // False if the transmitter does not start.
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
