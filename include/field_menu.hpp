#pragma once
#include <cstdint>

// The field test's menu. No hardware, so it can be tested on a computer.
// A code is only sent when OK is held, and only once per hold.
class FieldMenu {
public:
    enum Item : uint8_t { M, Up, Down, OnOff, Power, Items };
    static constexpr uint32_t HoldMs = 1000;
    static constexpr uint32_t OnOffHoldMs = 2000; // Longer, because it can start the heater.
    static constexpr uint8_t PowerLevels = 3;

    void up() { if (!holding_) selected_ = Item((selected_ + Items - 1) % Items); }
    void down() { if (!holding_) selected_ = Item((selected_ + 1) % Items); }

    // Called often with the state of the OK button. True when the selected code is to be sent.
    bool ok(bool pressed, uint32_t now) {
        if (!pressed) {
            released_ = true;
            holding_ = false;
            return false;
        }
        if (!holding_) {
            if (!released_) return false; // Held since startup or since the last transmission.
            released_ = false;
            if (selected_ == Power) {
                power_ = (power_ + 1) % PowerLevels;
                return false;
            }
            holding_ = true;
            since_ = now;
        }
        if (now - since_ < holdMs()) return false;
        holding_ = false;
        return true;
    }

    Item selected() const { return selected_; }
    uint8_t power() const { return power_; } // 0 is the lowest and is used at startup.
    uint8_t progress(uint32_t now) const { // Percent of the hold time
        if (!holding_) return 0;
        const uint32_t held = now - since_;
        return held >= holdMs() ? 100 : uint8_t(held * 100 / holdMs());
    }

private:
    uint32_t holdMs() const { return selected_ == OnOff ? OnOffHoldMs : HoldMs; }

    Item selected_ = M;
    uint8_t power_ = 0;
    bool released_ = false, holding_ = false;
    uint32_t since_ = 0;
};
