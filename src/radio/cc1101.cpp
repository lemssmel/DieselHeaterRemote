#include "cc1101.hpp"
#include "cc1101_link.hpp"

namespace {
constexpr uint8_t Reset = 0x30, Receive = 0x34, Transmit = 0x35, Idle = 0x36, PowerDown = 0x39, FlushReceive = 0x3A, FlushSend = 0x3B;
constexpr uint8_t StatusVersion = 0x31, StatusState = 0x35, StatusReceived = 0x3B;
constexpr uint8_t StateIdle = 0x01, StateReceive = 0x0D, StateOverflow = 0x11, StateTransmit = 0x13, StateUnderflow = 0x16;
constexpr uint8_t Fifo = 0x3F, PowerTable = 0x3E, Burst = 0x40, Read = 0x80;

struct Setting {
    uint8_t reg, value;
};
constexpr Setting Settings[] = {
    {0x02, 0x2E}, // IOCFG0: the chip releases GDO0, which becomes the data input when transmitting
    {0x08, 0x32}, // PKTCTRL0: asynchronous data, unlimited length
    {0x0B, 0x06}, // FSCTRL1
    {0x0D, 0x10}, {0x0E, 0xB0}, {0x0F, 0x71}, // FREQ: 433.92 MHz with a 26 MHz crystal
    {0x10, 0xCA}, {0x11, 0x83}, // MDMCFG4/3: 38.4 kBaud, so that data is sampled every 3.3 us
    {0x12, 0x30}, // MDMCFG2: OOK, no sync word
    {0x18, 0x18}, // MCSM0: calibrate when transmission starts
    {0x22, 0x11}, // FREND0: OOK switches between entries 0 and 1 in the power table
    {0x23, 0xE9}, {0x24, 0x2A}, {0x25, 0x00}, {0x26, 0x1F}, // FSCAL
    {0x2C, 0x81}, {0x2D, 0x35}, {0x2E, 0x09}, // TEST
};
} // namespace

bool Cc1101::select() {
    spi_.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(cs_, LOW);
    // MISO goes low when the chip is ready.
    const uint32_t start = micros();
    while (digitalRead(miso_)) {
        if (micros() - start > 5000) {
            deselect();
            return false;
        }
    }
    return true;
}

void Cc1101::deselect() {
    digitalWrite(cs_, HIGH);
    spi_.endTransaction();
}

bool Cc1101::strobe(uint8_t command) {
    if (!select()) return false;
    spi_.transfer(command);
    deselect();
    return true;
}

bool Cc1101::write(uint8_t reg, uint8_t value) {
    if (!select()) return false;
    spi_.transfer(reg);
    spi_.transfer(value);
    deselect();
    return true;
}

bool Cc1101::readStatus(uint8_t reg, uint8_t &value) {
    if (!select()) return false;
    spi_.transfer(reg | Read | Burst);
    value = spi_.transfer(0);
    deselect();
    return true;
}

bool Cc1101::reset() {
    // After reset the chip outputs a clock on GDO0. Do not drive the pin until that is turned off.
    pinMode(gdo0_, INPUT);
    pinMode(cs_, OUTPUT);
    digitalWrite(cs_, HIGH);
    delay(1);
    if (!strobe(Reset)) return false;
    delay(2);
    if (!readStatus(StatusVersion, version_) || version_ == 0x00 || version_ == 0xFF) return false;
    return true;
}

bool Cc1101::setPower(uint8_t off, uint8_t on) {
    if (!select()) return false;
    spi_.transfer(PowerTable | Burst);
    spi_.transfer(off);
    spi_.transfer(on);
    deselect();
    return true;
}

bool Cc1101::begin(Power power) {
    if (!reset()) return false;
    for (const Setting &setting : Settings)
        if (!write(setting.reg, setting.value)) return false;

    // Entry 0 is carrier off, entry 1 is carrier on.
    if (!setPower(0x00, uint8_t(power))) return false;

    digitalWrite(gdo0_, LOW);
    pinMode(gdo0_, OUTPUT);
    return strobe(Idle);
}

bool Cc1101::startTransmit() {
    carrier(false);
    if (!strobe(Transmit)) return false;
    const uint32_t start = micros();
    uint8_t state = 0;
    while (micros() - start < 5000)
        if (readStatus(StatusState, state) && (state & 0x1F) == StateTransmit) return true;
    stop();
    return false;
}

void Cc1101::stop() {
    carrier(false);
    strobe(Idle);
}

// Status values that change while they are read can be wrong, so they are read until two are equal.
bool Cc1101::readStable(uint8_t reg, uint8_t &value) {
    uint8_t previous;
    if (!readStatus(reg, previous)) return false;
    for (int i = 0; i < 8; ++i) {
        if (!readStatus(reg, value)) return false;
        if (value == previous) return true;
        previous = value;
    }
    return false;
}

bool Cc1101::listen() {
    return strobe(Idle) && strobe(FlushReceive) && strobe(FlushSend) && strobe(Receive);
}

bool Cc1101::beginLink(Power power) {
    if (!reset()) return false;
    for (const cc1101link::Setting &setting : cc1101link::Settings)
        if (!write(setting.reg, setting.value)) return false;
    // Entry 0 is used all the time.
    return setPower(uint8_t(power), 0x00) && listen();
}

void Cc1101::powerDown() {
    strobe(Idle);
    strobe(PowerDown); // Takes effect when CS goes high.
}

bool Cc1101::sendPacket(const uint8_t *data, size_t size) {
    if (size == 0 || size > cc1101link::MaxPayload) return false;
    if (!strobe(Idle) || !strobe(FlushReceive) || !strobe(FlushSend) || !select()) return false;
    spi_.transfer(Fifo | Burst);
    spi_.transfer(uint8_t(size));
    for (size_t i = 0; i < size; ++i) spi_.transfer(data[i]);
    deselect();
    if (!strobe(Transmit)) return false;
    // The chip goes to receive by itself when the packet has been sent.
    const uint32_t start = millis(), longest = cc1101link::airtimeMs(size) + 20;
    bool transmitting = false;
    while (millis() - start < longest) {
        uint8_t state;
        if (!readStable(StatusState, state)) break;
        state &= 0x1F;
        if (state == StateTransmit) transmitting = true;
        if (state == StateUnderflow) break;
        if (transmitting && state == StateReceive) return true;
        delayMicroseconds(200);
    }
    listen();
    return false;
}

bool Cc1101::receivePacket(uint8_t *data, size_t &size, int &dbm) {
    uint8_t state, count;
    if (!readStable(StatusState, state)) return false;
    state &= 0x1F;
    if (state == StateOverflow || state == StateUnderflow) {
        listen();
        return false;
    }
    if (state != StateIdle) return false; // Still receiving. Idle means that a packet is finished.

    uint8_t fifo[cc1101link::MaxPayload + 3];
    size = 0;
    if (readStable(StatusReceived, count) && count >= 4 && count <= sizeof fifo && select()) {
        spi_.transfer(Fifo | Burst | Read);
        for (uint8_t i = 0; i < count; ++i) fifo[i] = spi_.transfer(0);
        deselect();
        size = cc1101link::payloadSize(fifo, count);
        for (size_t i = 0; i < size; ++i) data[i] = fifo[i + 1];
        dbm = cc1101link::dbm(fifo[count - 2]);
    }
    listen();
    return size > 0;
}
