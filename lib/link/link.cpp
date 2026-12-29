#include "link.hpp"

#include "siphash.hpp"

using model::Request;
using model::Status;

namespace radiolink {
namespace {
// The first byte is version and type. Raise the version if the format changes.
enum Type : uint8_t { Poll = 0x11, Command = 0x12, Report = 0x13 };
constexpr size_t MacSize = 8;
constexpr size_t PollSize = 5, CommandSize = 10, ReportSize = 19; // Without the signature
constexpr int16_t Missing = INT16_MIN;

class Writer {
public:
    Writer(Packet &packet, Type type) : p_(packet) { p_.size = 0; u8(type); }
    void u8(uint8_t x) { p_.data[p_.size++] = x; }
    void u16(uint16_t x) { u8(uint8_t(x)); u8(uint8_t(x >> 8)); }
    void u32(uint32_t x) { u16(uint16_t(x)); u16(uint16_t(x >> 16)); }
    void value(float x, float scale) {
        if (std::isnan(x)) return u16(uint16_t(Missing));
        x *= scale;
        const float limited = x > 32767 ? 32767 : x < -32767 ? -32767 : x;
        u16(uint16_t(int16_t(std::lround(limited))));
    }
    void sign(const Key &key) {
        const uint64_t mac = siphash(key.bytes, p_.data, p_.size);
        for (size_t i = 0; i < MacSize; ++i) u8(uint8_t(mac >> (8 * i)));
    }

private:
    Packet &p_;
};

class Reader {
public:
    explicit Reader(const Packet &packet) : p_(packet.data + 1) {}
    uint8_t u8() { return *p_++; }
    uint16_t u16() { const uint16_t low = u8(); return uint16_t(low | u8() << 8); }
    uint32_t u32() { const uint32_t low = u16(); return low | uint32_t(u16()) << 16; }
    float value(float scale) {
        const int16_t x = int16_t(u16());
        return x == Missing ? NAN : x / scale;
    }

private:
    const uint8_t *p_;
};

bool genuine(const Key &key, const Packet &packet, Type type, size_t size) {
    if (!key.valid() || packet.size != size + MacSize || packet.data[0] != type) return false;
    const uint64_t mac = siphash(key.bytes, packet.data, size);
    uint8_t difference = 0;
    for (size_t i = 0; i < MacSize; ++i) difference |= packet.data[size + i] ^ uint8_t(mac >> (8 * i));
    return difference == 0;
}
} // namespace

bool Remote::command(Request request, uint32_t now) {
    if (!haveToken_ || request == Request::None || request_ != Request::None) return false;
    request_ = request;
    attempts_ = 0;
    sentAt_ = now - RetryMs; // Send at once
    result_ = Result::None;
    return true;
}

bool Remote::transmit(uint32_t now, uint32_t random, Packet &packet) {
    if (!key_.valid()) return false;
    if (request_ != Request::None) {
        if (now - sentAt_ < RetryMs) return false;
        if (attempts_ == Attempts) {
            request_ = Request::None;
            result_ = Result::NoAnswer;
            waiting_ = false;
            return false;
        }
        if (attempts_++ == 0) { // Retries are exactly the same message
            nonce_ = random;
            Writer w(command_, Command);
            w.u32(nonce_);
            w.u32(token_);
            w.u8(uint8_t(request_));
            w.sign(key_);
            haveToken_ = false; // The token is used up
        }
        packet = command_;
    } else {
        if (started_ && now - sentAt_ < pollMs_) return false;
        nonce_ = random;
        Writer w(packet, Poll);
        w.u32(nonce_);
        w.sign(key_);
    }
    started_ = waiting_ = true;
    sentAt_ = now;
    return true;
}

void Remote::receive(const Packet &packet, uint32_t now) {
    if (!waiting_ || !genuine(key_, packet, Report, ReportSize)) return;
    Reader r(packet);
    if (r.u32() != nonce_) return;
    const uint32_t token = r.u32();
    const uint8_t result = r.u8(), heater = r.u8();
    if (heater > uint8_t(model::Heater::Fault) || result > uint8_t(Result::Rejected)) return;
    waiting_ = false;
    token_ = token;
    haveToken_ = true;
    status_.received = true;
    status_.receivedMs = now;
    status_.heater = model::Heater(heater);
    status_.airC = r.value(10);
    status_.exhaustC = r.value(10);
    status_.volts = r.value(100);
    status_.amps = r.value(100);
    if (request_ != Request::None && attempts_ > 0) {
        result_ = Result(result) == Result::Accepted ? Result::Accepted : Result::Rejected;
        request_ = Request::None;
    }
}

Result Remote::takeResult() {
    const Result result = result_;
    result_ = Result::None;
    return result;
}

bool Heater::receive(const Packet &packet, const Status &status, bool ready, uint32_t now, uint32_t random,
                     Packet &reply, Request &execute) {
    execute = Request::None;
    Result result = Result::None;
    uint32_t nonce;
    if (genuine(key_, packet, Poll, PollSize)) {
        nonce = Reader(packet).u32();
    } else if (genuine(key_, packet, Command, CommandSize)) {
        Reader r(packet);
        nonce = r.u32();
        const uint32_t token = r.u32();
        const Request request = Request(r.u8());
        if (haveLast_ && token == lastToken_ && nonce == lastNonce_) {
            result = Result::Accepted; // The answer was lost. Do not run it again.
        } else if (ready && haveToken_ && token == token_ && now - issuedAt_ < ExpireMs &&
                   request != Request::None && request == model::allowed(status.heater)) {
            result = Result::Accepted;
            execute = request;
            haveLast_ = true;
            lastToken_ = token;
            lastNonce_ = nonce;
            haveToken_ = false;
        } else {
            result = Result::Rejected;
        }
    } else {
        return false;
    }

    if (!haveToken_ || now - issuedAt_ >= RenewMs) {
        token_ = random;
        if (haveLast_ && token_ == lastToken_) ++token_;
        issuedAt_ = now;
        haveToken_ = true;
    }
    Writer w(reply, Report);
    w.u32(nonce);
    w.u32(token_);
    w.u8(uint8_t(result));
    w.u8(uint8_t(status.heater));
    w.value(status.airC, 10);
    w.value(status.exhaustC, 10);
    w.value(status.volts, 100);
    w.value(status.amps, 100);
    w.sign(key_);
    return true;
}

} // namespace radiolink
