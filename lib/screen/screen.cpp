#include "screen.hpp"

#include <cstdio>

using namespace ui;

namespace {
const uint8_t *const Small = u8g2_font_6x10_tf;
const uint8_t *const Medium = u8g2_font_helvB12_tf;
const uint8_t *const Large = u8g2_font_helvB14_tf;

void text(u8g2_t *d, const uint8_t *font, int x, int y, const char *s) {
    u8g2_SetFont(d, font);
    u8g2_DrawUTF8(d, x, y, s);
}

void centered(u8g2_t *d, const uint8_t *font, int middle, int y, const char *s) {
    u8g2_SetFont(d, font);
    u8g2_DrawUTF8(d, middle - int(u8g2_GetUTF8Width(d, s)) / 2, y, s);
}

void right(u8g2_t *d, const uint8_t *font, int edge, int y, const char *s) {
    u8g2_SetFont(d, font);
    u8g2_DrawUTF8(d, edge - int(u8g2_GetUTF8Width(d, s)), y, s);
}

// Value with its unit, or -- if it is missing.
const char *number(char (&out)[16], float value, int decimals, const char *unit) {
    if (std::isnan(value)) {
        snprintf(out, sizeof out, "--");
        return out;
    }
    snprintf(out, sizeof out, "%.*f%s", decimals, double(value), unit);
    return out;
}

void topBar(u8g2_t *d, bool contact, int battery, bool demo) {
    text(d, Small, 0, 8, demo ? "DEMO" : contact ? "Connected" : "No contact");
    if (demo && !contact) text(d, Small, 30, 8, "No contact");
    u8g2_DrawFrame(d, 108, 1, 18, 8);
    u8g2_DrawBox(d, 126, 3, 2, 4);
    if (battery < 0) centered(d, Small, 117, 9, "?");
    else u8g2_DrawBox(d, 110, 3, 14 * (battery > 100 ? 100 : battery) / 100, 4);
    u8g2_DrawHLine(d, 0, 11, 128);
}

const char *name(Heater heater) {
    switch (heater) {
    case Heater::Off: return "Off";
    case Heater::Starting: return "Starting";
    case Heater::Running: return "Running";
    case Heater::Cooling: return "Cooling";
    case Heater::Fault: return "Fault";
    case Heater::Unknown: break;
    }
    return "Unknown";
}

void statusPage(u8g2_t *d, const Status &s, Heater heater) {
    char value[16];
    centered(d, Large, 64, 30, name(heater));
    centered(d, Small, 32, 44, "Air");
    centered(d, Medium, 32, 60, number(value, s.airC, 1, "°C"));
    centered(d, Small, 96, 44, "Exhaust");
    centered(d, Medium, 96, 60, number(value, s.exhaustC, 0, "°C"));
    u8g2_DrawVLine(d, 64, 38, 26);
}

void valuesPage(u8g2_t *d, const Status &s) {
    char value[16];
    const struct {
        const char *label;
        float value;
        int decimals;
        const char *unit;
    } rows[] = {{"Air", s.airC, 1, " °C"},
                {"Exhaust", s.exhaustC, 0, " °C"},
                {"Voltage", s.volts, 1, " V"},
                {"Current", s.amps, 1, " A"}};
    int y = 22;
    for (const auto &row : rows) {
        text(d, Small, 2, y, row.label);
        right(d, Small, 126, y, number(value, row.value, row.decimals, row.unit));
        y += 13;
    }
}

void choice(u8g2_t *d, int x, const char *label, bool selected) {
    if (selected) u8g2_DrawRBox(d, x, 44, 48, 18, 3);
    else u8g2_DrawRFrame(d, x, 44, 48, 18, 3);
    u8g2_SetDrawColor(d, selected ? 0 : 1);
    centered(d, Medium, x + 24, 58, label);
    u8g2_SetDrawColor(d, 1);
}

void messagePage(u8g2_t *d, Message message) {
    const char *title = "", *first = "", *second = "";
    switch (message) {
    case Message::NoContact: title = "No contact"; first = "Cannot reach the"; second = "heater unit"; break;
    case Message::UnknownStatus: title = "Unknown state"; first = "Check the heater"; second = "on site"; break;
    case Message::Cooling: title = "Cooling"; first = "Wait until the"; second = "heater is off"; break;
    case Message::Fault: title = "Fault"; first = "Check the heater"; second = "on site"; break;
    case Message::NoReaction: title = "No reaction"; first = "Check the heater"; second = "before you try again"; break;
    case Message::Rejected: title = "Not done"; first = "The heater unit"; second = "declined. Try again"; break;
    }
    centered(d, Medium, 64, 29, title);
    centered(d, Small, 64, 45, first);
    centered(d, Small, 64, 58, second);
}
} // namespace

void drawScreen(u8g2_t *d, const Ui &ui, int battery, bool demo, uint32_t now) {
    u8g2_ClearBuffer(d);
    u8g2_SetDrawColor(d, 1);
    if (ui.screen() == Screen::Asleep) return;

    const bool contact = ui.contact(now);
    topBar(d, contact, battery, demo);
    // Old readings are not shown as if they were current.
    const Status status = contact ? ui.status() : Status();
    const bool start = ui.pending() == Request::Start;
    switch (ui.screen()) {
    case Screen::Status: statusPage(d, status, ui.heater(now)); break;
    case Screen::Values: valuesPage(d, status); break;
    case Screen::Confirm:
        centered(d, Medium, 64, 32, start ? "Start?" : "Turn off?");
        choice(d, 10, "Yes", ui.yesSelected());
        choice(d, 70, "No", !ui.yesSelected());
        break;
    case Screen::Waiting: {
        centered(d, Medium, 64, 32, start ? "Starting" : "Turning off");
        centered(d, Small, 64, 46, "Waiting for heater");
        for (unsigned i = 0; i < 3; ++i)
            if (now / 400 % 3 == i) u8g2_DrawDisc(d, 54 + 10 * i, 57, 3, U8G2_DRAW_ALL);
            else u8g2_DrawCircle(d, 54 + 10 * i, 57, 2, U8G2_DRAW_ALL);
        break;
    }
    case Screen::Message: messagePage(d, ui.message()); break;
    case Screen::Asleep: break;
    }
}
