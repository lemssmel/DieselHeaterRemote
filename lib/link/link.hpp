#pragma once
#include <cstddef>
#include <cstdint>

#include "model.hpp"

// The radio link between the remote and the heater unit, without the radio itself.
//
// The remote asks and the heater unit always answers with its status:
//   Poll    -> Status
//   Command -> Status with the result
//
// - Every message is signed with a shared key. The content is not secret.
// - Every question has a random number that the answer repeats, so old answers cannot be replayed.
// - Every status has a one-time token that a command must contain. It changes after every
//   command that is run and it expires, so a recorded command does not work later.
// - If the answer is lost, the same command is sent again, but the heater unit runs it only once.
namespace radiolink {

struct Key {
    uint8_t bytes[16];
    bool valid() const { // All zeros means the key is missing.
        for (uint8_t b : bytes)
            if (b) return true;
        return false;
    }
};

struct Packet {
    static constexpr size_t Capacity = 32;
    uint8_t data[Capacity] = {};
    size_t size = 0;
};

enum class Result : uint8_t {
    None,
    Accepted,  // The heater unit has received the command
    Rejected,  // Wrong state, token or timing. Nothing was sent to the heater
    NoAnswer,  // No answer. The command may still have arrived
};

class Remote {
public:
    static constexpr uint32_t PollMs = 2000;
    static constexpr uint32_t RetryMs = 300;
    static constexpr unsigned Attempts = 5;

    explicit Remote(const Key &key) : key_(key) {}

    // False if there is no token or if a command is already on its way.
    bool command(model::Request request, uint32_t now);
    // Time between questions, PollMs from the start. A question that is already late is sent at once.
    void pollEvery(uint32_t ms) { pollMs_ = ms; }
    // True when packet must be sent now. random is a new random number for every call.
    bool transmit(uint32_t now, uint32_t random, Packet &packet);
    void receive(const Packet &packet, uint32_t now);

    const model::Status &status() const { return status_; }
    Result takeResult();

private:
    Key key_;
    model::Status status_;
    bool haveToken_ = false, waiting_ = false, started_ = false;
    uint32_t token_ = 0, nonce_ = 0, sentAt_ = 0, pollMs_ = PollMs;
    model::Request request_ = model::Request::None;
    unsigned attempts_ = 0;
    Packet command_;
    Result result_ = Result::None;
};

class Heater {
public:
    static constexpr uint32_t RenewMs = 5000;   // Older tokens are replaced at the next question
    static constexpr uint32_t ExpireMs = 20000; // Older tokens are not valid

    explicit Heater(const Key &key) : key_(key) {}

    // True when reply must be sent. execute is the command to run, usually None.
    // ready is false while an earlier command is in progress, and new ones are then rejected.
    bool receive(const Packet &packet, const model::Status &status, bool ready, uint32_t now, uint32_t random,
                 Packet &reply, model::Request &execute);

private:
    Key key_;
    bool haveToken_ = false, haveLast_ = false;
    uint32_t token_ = 0, issuedAt_ = 0;
    uint32_t lastToken_ = 0, lastNonce_ = 0; // The last command that was run
};

} // namespace radiolink
