#pragma once
#include <clib/u8g2.h>
#include <cstdint>

#include "ui.hpp"

// Ritar menyerna på en skärm med 128x64 punkter. batteryPercent under 0 betyder okänt.
void drawScreen(u8g2_t *display, const ui::Ui &ui, int batteryPercent, bool demo, uint32_t now);
