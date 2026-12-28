#pragma once
#include <cmath>
#include <cstdint>

// Fjärrkontrollens menyer. Ingen hårdvara, så allt går att testa på datorn.
namespace ui {

enum class Heater : uint8_t { Unknown, Off, Starting, Running, Cooling, Fault };
enum class Button : uint8_t { Up, Down, Ok };
enum class Request : uint8_t { None, Start, Stop };
enum class Screen : uint8_t { Status, Values, Confirm, Waiting, Message, Asleep };
enum class Message : uint8_t { NoContact, UnknownStatus, Cooling, Fault, NoReaction };

// Senaste rapporten från värmarenheten. NAN betyder att värdet saknas.
struct Status {
    bool received = false;
    uint32_t receivedMs = 0;
    Heater heater = Heater::Unknown;
    float airC = NAN, exhaustC = NAN, volts = NAN, amps = NAN;
};

class Ui {
public:
    static constexpr uint32_t ContactMs = 15000; // Äldre rapporter räknas inte.
    static constexpr uint32_t SleepMs = 30000;
    static constexpr uint32_t ReactionMs = 45000; // Preliminärt, bestäms från loggarna.

    void setStatus(const Status &status) { status_ = status; }
    void press(Button button, uint32_t now);
    void update(uint32_t now); // Anropas ofta, även utan knapptryck.
    Request takeRequest();     // Kommandot som ska sändas, en enda gång.

    Screen screen() const { return screen_; }
    Message message() const { return message_; }
    Request pending() const { return pending_; } // Vid Confirm och Waiting.
    bool yesSelected() const { return yes_; }
    const Status &status() const { return status_; }
    bool contact(uint32_t now) const { return status_.received && now - status_.receivedMs < ContactMs; }
    Heater heater(uint32_t now) const { return contact(now) ? status_.heater : Heater::Unknown; }

private:
    void choose(uint32_t now);
    void show(Message message) { message_ = message; screen_ = Screen::Message; }
    static Request allowed(Heater heater);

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
