#pragma once
#include <cstdint>

#include "model.hpp"

// The remote's menus. No hardware, so everything can be tested on a computer.
namespace ui {

using model::Heater;
using model::Request;
using model::Status;

enum class Button : uint8_t { Up, Down, Ok };
enum class Screen : uint8_t { Status, Values, Confirm, Waiting, Message, Asleep };
enum class Message : uint8_t { NoContact, UnknownStatus, Cooling, Fault, NoReaction, Rejected };

class Ui {
public:
    static constexpr uint32_t ContactMs = 15000; // Older reports do not count.
    static constexpr uint32_t SleepMs = 30000;
    static constexpr uint32_t ReactionMs = 45000; // Preliminary, to be set from the logs.

    void setStatus(const Status &status) { status_ = status; }
    void press(Button button, uint32_t now);
    void update(uint32_t now); // Called often, also without button presses.
    Request takeRequest();     // The command to send, only once.
    void reject(uint32_t now); // The heater unit did not run the command.

    Screen screen() const { return screen_; }
    Message message() const { return message_; }
    Request pending() const { return pending_; } // During Confirm and Waiting.
    bool yesSelected() const { return yes_; }
    const Status &status() const { return status_; }
    bool contact(uint32_t now) const { return status_.received && now - status_.receivedMs < ContactMs; }
    Heater heater(uint32_t now) const { return contact(now) ? status_.heater : Heater::Unknown; }

private:
    void choose(uint32_t now);
    void show(Message message) { message_ = message; screen_ = Screen::Message; }

    Status status_;
    Screen screen_ = Screen::Status;
    Message message_ = Message::NoContact;
    Request pending_ = Request::None;
    Request request_ = Request::None;
    Heater previous_ = Heater::Unknown;
    bool yes_ = false;
    uint32_t lastPress_ = 0, sentAt_ = 0;
};

} // namespace ui
