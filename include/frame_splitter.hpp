#pragma once
#include <cstddef>
#include <cstdint>

// Splits a stream of bytes into messages. A silent gap ends a message.
class FrameSplitter {
public:
    static constexpr size_t Capacity = 64;

    explicit FrameSplitter(uint32_t gapUs) : gapUs_(gapUs) {}

    // True when a message is complete. Read it and call clear() before the next add().
    bool ready(uint32_t nowUs) const {
        return size_ == Capacity || (size_ > 0 && uint32_t(nowUs - lastUs_) >= gapUs_);
    }
    void add(uint8_t value, uint32_t nowUs) {
        if (size_ < Capacity) data_[size_++] = value;
        lastUs_ = nowUs;
    }
    void clear() { size_ = 0; }

    const uint8_t *data() const { return data_; }
    size_t size() const { return size_; }

private:
    uint32_t gapUs_;
    uint32_t lastUs_ = 0;
    size_t size_ = 0;
    uint8_t data_[Capacity] = {};
};
