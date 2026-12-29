#pragma once
#include <cstddef>
#include <cstdint>

// Settings for our own link: GFSK, 4.8 kBaud, 25 kHz deviation and 102 kHz bandwidth.
// The formulas are from the CC1101 datasheet, with a 26 MHz crystal. No hardware, so that the
// values can be tested on a computer.
namespace cc1101link {

constexpr uint32_t CrystalHz = 26000000;
constexpr uint32_t FrequencyHz = 434400000; // Away from the original remote's 433.92 MHz
constexpr uint32_t FrequencyWord = uint32_t(((uint64_t(FrequencyHz) << 16) + CrystalHz / 2) / CrystalHz);
constexpr size_t MaxPayload = 32;
constexpr uint32_t BitsPerSecond = 4800;
constexpr size_t Overhead = 8 + 4 + 1 + 2; // Preamble, sync word, length and CRC

struct Setting {
    uint8_t reg, value;
};
constexpr Setting Settings[] = {
    {0x02, 0x2E}, // IOCFG0: GDO0 is not used and is released
    {0x04, 0xD3}, {0x05, 0x91}, // SYNC
    {0x06, MaxPayload}, // PKTLEN: longer packets are ignored
    {0x07, 0x04}, // PKTCTRL1: signal strength and CRC result are added after the packet
    {0x08, 0x45}, // PKTCTRL0: whitening, CRC, variable length
    {0x0B, 0x06}, // FSCTRL1
    {0x0D, uint8_t(FrequencyWord >> 16)}, {0x0E, uint8_t(FrequencyWord >> 8)}, {0x0F, uint8_t(FrequencyWord)},
    {0x10, 0xC7}, {0x11, 0x83}, // MDMCFG4/3: bandwidth and speed
    {0x12, 0x13}, // MDMCFG2: GFSK, 30 of 32 bits in the sync word must be right
    {0x13, 0x42}, // MDMCFG1: 8 bytes of preamble
    {0x15, 0x40}, // DEVIATN
    {0x17, 0x03}, // MCSM1: always send when asked, idle after a received packet, receive after sending
    {0x18, 0x18}, // MCSM0: calibrate when leaving idle
    {0x19, 0x16}, // FOCCFG
    {0x1B, 0x43}, {0x1C, 0x40}, {0x1D, 0x91}, // AGCCTRL
    {0x21, 0x56}, {0x22, 0x10}, // FREND: receiver, and power from entry 0 in the power table
    {0x23, 0xE9}, {0x24, 0x2A}, {0x25, 0x00}, {0x26, 0x1F}, // FSCAL
    {0x2C, 0x81}, {0x2D, 0x35}, {0x2E, 0x09}, // TEST
};

constexpr uint32_t airtimeMs(size_t payload) {
    return uint32_t(((payload + Overhead) * 8 * 1000 + BitsPerSecond - 1) / BitsPerSecond);
}

// Signal strength in dBm from the chip's value.
inline int dbm(uint8_t raw) { return (raw >= 128 ? int(raw) - 256 : int(raw)) / 2 - 74; }

// Checks what was read from the receive buffer: length, payload, signal strength, CRC result.
// Returns the payload's length, or 0 if the packet is damaged.
inline size_t payloadSize(const uint8_t *fifo, size_t size) {
    if (size < 4 || fifo[0] == 0 || fifo[0] > MaxPayload || size != size_t(fifo[0]) + 3) return 0;
    return fifo[size - 1] & 0x80 ? fifo[0] : 0;
}

} // namespace cc1101link
