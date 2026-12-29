#pragma once
#include <string>

#include "screen.hpp"

// The display's contents as text for a terminal, from the top left corner.
// Large: 128 x 32 characters, two pixels in each. Small: 64 x 16 characters, eight pixels in each.
inline std::string terminalImage(u8g2_t *display, bool large) {
    const uint8_t *buffer = u8g2_GetBufferPtr(display);
    auto pixel = [buffer](int x, int y) { return (buffer[x + y / 8 * 128] >> (y & 7) & 1) != 0; };
    std::string out = "\x1b[H";
    if (large) { // Half blocks
        for (int y = 0; y < 64; y += 2) {
            for (int x = 0; x < 128; ++x) {
                const bool a = pixel(x, y), b = pixel(x, y + 1);
                out += a && b ? "█" : a ? "▀" : b ? "▄" : " ";
            }
            out += "\x1b[K\r\n";
        }
    } else { // Braille
        static const int dots[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
        for (int y = 0; y < 64; y += 4) {
            for (int x = 0; x < 128; x += 2) {
                int code = 0;
                for (int r = 0; r < 4; ++r)
                    for (int c = 0; c < 2; ++c)
                        if (pixel(x + c, y + r)) code |= dots[r][c];
                out += char(0xE2);
                out += char(0xA0 | code >> 6);
                out += char(0x80 | (code & 0x3F));
            }
            out += "\x1b[K\r\n";
        }
    }
    return out;
}
