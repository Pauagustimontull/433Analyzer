/**
 * @file BitStream.h
 * @brief Mutable bit-level container with extraction helpers.
 *
 * Used by decoders to accumulate decoded bits and then extract
 * multi-bit fields (temperature, humidity, ID, etc.).
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include <cstring>

class BitStream {
public:
    static constexpr size_t MAX_BYTES = 64;   // 512 bits max

    BitStream() { clear(); }

    void clear() {
        memset(_data, 0, sizeof(_data));
        _bitCount = 0;
    }

    /** Append a single bit (0 or 1). */
    void addBit(uint8_t bit) {
        if (_bitCount >= MAX_BYTES * 8) return;
        size_t byteIdx = _bitCount / 8;
        size_t bitIdx  = 7 - (_bitCount % 8);   // MSB-first
        if (bit) _data[byteIdx] |= (1 << bitIdx);
        _bitCount++;
    }

    /** Append a byte (MSB first). */
    void addByte(uint8_t b) {
        for (int i = 7; i >= 0; i--) {
            addBit((b >> i) & 1);
        }
    }

    /** Get a single bit (0 or 1) at position `pos`. */
    uint8_t getBit(size_t pos) const {
        if (pos >= _bitCount) return 0;
        return (_data[pos / 8] >> (7 - (pos % 8))) & 1;
    }

    /** Extract `count` bits starting at `start` as an unsigned integer. */
    uint32_t getBits(size_t start, size_t count) const {
        uint32_t result = 0;
        for (size_t i = 0; i < count && (start + i) < _bitCount; i++) {
            result = (result << 1) | getBit(start + i);
        }
        return result;
    }

    /** Extract a signed integer (two's complement). */
    int32_t getSignedBits(size_t start, size_t count) const {
        uint32_t raw = getBits(start, count);
        if (raw & (1U << (count - 1))) {
            raw |= ~((1U << count) - 1);   // sign-extend
        }
        return static_cast<int32_t>(raw);
    }

    /** Get a full byte at byte-offset. */
    uint8_t getByte(size_t byteIdx) const {
        return (byteIdx < MAX_BYTES) ? _data[byteIdx] : 0;
    }

    /** Direct pointer to raw data. */
    const uint8_t* data() const { return _data; }
    uint8_t*       data()       { return _data; }

    size_t bitCount()  const { return _bitCount; }
    size_t byteCount() const { return (_bitCount + 7) / 8; }

    /** Print bits as hex string to buffer. */
    void toHex(char* buf, size_t bufLen) const {
        size_t bytes = byteCount();
        size_t pos   = 0;
        for (size_t i = 0; i < bytes && pos + 2 < bufLen; i++) {
            pos += snprintf(buf + pos, bufLen - pos, "%02X", _data[i]);
        }
    }

    /** Invert all bits. */
    void invert() {
        for (size_t i = 0; i < byteCount(); i++) {
            _data[i] = ~_data[i];
        }
    }

    /** Reflect (reverse) bit order within each byte. */
    void reflectBytes() {
        for (size_t i = 0; i < byteCount(); i++) {
            uint8_t b = _data[i];
            b = ((b & 0xF0) >> 4) | ((b & 0x0F) << 4);
            b = ((b & 0xCC) >> 2) | ((b & 0x33) << 2);
            b = ((b & 0xAA) >> 1) | ((b & 0x55) << 1);
            _data[i] = b;
        }
    }

private:
    uint8_t _data[MAX_BYTES];
    size_t  _bitCount = 0;
};
