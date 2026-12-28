#include "cc1101.hpp"

namespace {
constexpr uint8_t Reset = 0x30, Transmit = 0x35, Idle = 0x36;
constexpr uint8_t StatusVersion = 0x31, StatusState = 0x35;
constexpr uint8_t StateTransmit = 0x13;
constexpr uint8_t PowerTable = 0x3E, Burst = 0x40, Read = 0x80;

struct Setting {
    uint8_t reg, value;
};
constexpr Setting Settings[] = {
    {0x02, 0x2E}, // IOCFG0: kretsen släpper GDO0, som blir dataingång vid sändning
    {0x08, 0x32}, // PKTCTRL0: asynkron data, obegränsad längd
    {0x0B, 0x06}, // FSCTRL1
    {0x0D, 0x10}, {0x0E, 0xB0}, {0x0F, 0x71}, // FREQ: 433,92 MHz med 26 MHz-kristall
    {0x10, 0xCA}, {0x11, 0x83}, // MDMCFG4/3: 38,4 kBaud, så att data läses av var 3,3 us
    {0x12, 0x30}, // MDMCFG2: OOK, inget synkord
    {0x18, 0x18}, // MCSM0: kalibrera när sändningen startar
    {0x22, 0x11}, // FREND0: OOK växlar mellan plats 0 och 1 i effekttabellen
    {0x23, 0xE9}, {0x24, 0x2A}, {0x25, 0x00}, {0x26, 0x1F}, // FSCAL
    {0x2C, 0x81}, {0x2D, 0x35}, {0x2E, 0x09}, // TEST
};
} // namespace

bool Cc1101::select() {
    spi_.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(cs_, LOW);
    // MISO går låg när kretsen är redo.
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

bool Cc1101::begin(Power power) {
    // Efter omstart sänder kretsen en klocksignal på GDO0. Driv inte pinnen förrän den är avstängd.
    pinMode(gdo0_, INPUT);
    pinMode(cs_, OUTPUT);
    digitalWrite(cs_, HIGH);
    delay(1);
    if (!strobe(Reset)) return false;
    delay(2);
    if (!readStatus(StatusVersion, version_) || version_ == 0x00 || version_ == 0xFF) return false;
    for (const Setting &setting : Settings)
        if (!write(setting.reg, setting.value)) return false;

    // Plats 0 är bärvåg av, plats 1 är bärvåg på.
    if (!select()) return false;
    spi_.transfer(PowerTable | Burst);
    spi_.transfer(0x00);
    spi_.transfer(uint8_t(power));
    deselect();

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
