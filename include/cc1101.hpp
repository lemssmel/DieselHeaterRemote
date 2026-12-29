#pragma once
#include <Arduino.h>
#include <SPI.h>

// CC1101 on 433 MHz, used in one of two ways at a time:
// - begin: OOK transmitter on 433.92 MHz, as the original remote. GDO0 keys the carrier directly:
//   high is on, low is off.
// - beginLink: our own link in both directions, see cc1101_link.hpp. GDO0 is not used.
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

    // For our own link. 10 mW is generally the limit without a licence in the EU.
    static constexpr Power LinkPower = Power::Plus10dBm;
    bool beginLink(Power power = LinkPower); // Starts to receive.
    void powerDown(); // Almost no current. Some settings are lost, so call beginLink or begin again after it.
    // Sends a packet and then receives again. Returns when it has been sent, after up to 80 ms.
    bool sendPacket(const uint8_t *data, size_t size);
    // True when a whole, undamaged packet has arrived. Call often. data must hold 32 bytes.
    bool receivePacket(uint8_t *data, size_t &size, int &dbm);

private:
    bool reset();
    bool setPower(uint8_t off, uint8_t on);
    bool readStable(uint8_t reg, uint8_t &value);
    bool listen();
    bool select();
    void deselect();
    bool strobe(uint8_t command);
    bool write(uint8_t reg, uint8_t value);
    bool readStatus(uint8_t reg, uint8_t &value);

    SPIClass &spi_;
    int cs_, miso_, gdo0_;
    uint8_t version_ = 0;
};
