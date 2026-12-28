#pragma once
#include <cstddef>
#include <cstdint>

#include "model.hpp"

// Radiolänken mellan fjärrkontrollen och värmarenheten, utan själva radion.
//
// Fjärrkontrollen frågar och värmarenheten svarar alltid med sin status:
//   Poll    -> Status
//   Command -> Status med resultatet
//
// - Varje meddelande är signerat med en gemensam nyckel. Innehållet är inte hemligt.
// - Varje fråga har ett slumptal som svaret upprepar, så gamla svar går inte att spela upp igen.
// - Varje status har en engångsbiljett som ett kommando måste innehålla. Den byts efter varje
//   utfört kommando och blir för gammal, så ett inspelat kommando fungerar inte senare.
// - Tappas svaret sänds samma kommando igen, men värmarenheten utför det bara en gång.
namespace radiolink {

struct Key {
    uint8_t bytes[16];
    bool valid() const { // Bara nollor betyder att nyckeln saknas.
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
    Accepted,  // Värmarenheten har tagit emot kommandot
    Rejected,  // Statusen eller biljetten stämde inte, inget är sänt till värmaren
    NoAnswer,  // Inget svar. Kommandot kan ändå ha kommit fram
};

class Remote {
public:
    static constexpr uint32_t PollMs = 2000;
    static constexpr uint32_t RetryMs = 300;
    static constexpr unsigned Attempts = 5;

    explicit Remote(const Key &key) : key_(key) {}

    // Falskt om det inte finns någon biljett eller om ett kommando redan är på väg.
    bool command(model::Request request, uint32_t now);
    // Sant när packet ska sändas nu. random är ett nytt slumptal för varje anrop.
    bool transmit(uint32_t now, uint32_t random, Packet &packet);
    void receive(const Packet &packet, uint32_t now);

    const model::Status &status() const { return status_; }
    Result takeResult();

private:
    Key key_;
    model::Status status_;
    bool haveToken_ = false, waiting_ = false, started_ = false;
    uint32_t token_ = 0, nonce_ = 0, sentAt_ = 0;
    model::Request request_ = model::Request::None;
    unsigned attempts_ = 0;
    Packet command_;
    Result result_ = Result::None;
};

class Heater {
public:
    static constexpr uint32_t RenewMs = 5000;   // Äldre biljetter byts vid nästa fråga
    static constexpr uint32_t ExpireMs = 20000; // Äldre biljetter gäller inte

    explicit Heater(const Key &key) : key_(key) {}

    // Sant när reply ska sändas. execute är kommandot som ska utföras, oftast None.
    // ready är falskt medan ett tidigare kommando pågår, och då avvisas nya.
    bool receive(const Packet &packet, const model::Status &status, bool ready, uint32_t now, uint32_t random,
                 Packet &reply, model::Request &execute);

private:
    Key key_;
    bool haveToken_ = false, haveLast_ = false;
    uint32_t token_ = 0, issuedAt_ = 0;
    uint32_t lastToken_ = 0, lastNonce_ = 0; // Senast utförda kommando
};

} // namespace radiolink
