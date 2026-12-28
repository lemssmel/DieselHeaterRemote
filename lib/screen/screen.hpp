#pragma once
#include <clib/u8g2.h>
#include <cstdint>

#include "ui.hpp"

// Draws the menus on a 128x64 pixel display. batteryPercent below 0 means unknown.
void drawScreen(u8g2_t *display, const ui::Ui &ui, int batteryPercent, bool demo, uint32_t now);
