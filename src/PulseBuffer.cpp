/**
 * @file PulseBuffer.cpp
 * @brief Circular pulse buffer implementation.
 */

#include "PulseBuffer.h"
#include <cstring>

PulseBuffer::PulseBuffer() {
    clear();
}

void IRAM_ATTR PulseBuffer::push(uint16_t duration, uint8_t level) {
    _ring[_head] = { duration, level };
    _head = (_head + 1) % RF433_MAX_PULSES;
    if (_count < RF433_MAX_PULSES) {
        _count++;
    } else {
        // Overflow – advance tail (discard oldest)
        _tail = (_tail + 1) % RF433_MAX_PULSES;
    }
}

void IRAM_ATTR PulseBuffer::markGap() {
    _frameEnd = _head;
    _gapFlag  = true;
}

size_t PulseBuffer::available() const {
    return _count;
}

bool PulseBuffer::frameReady() const {
    return _gapFlag;
}

size_t PulseBuffer::extractFrame(uint16_t* durations, uint8_t* levels, size_t maxLen) {
    if (!_gapFlag) return 0;

    // Calculate frame length
    size_t end = _frameEnd;
    size_t len = 0;
    size_t idx = _tail;

    // Count pulses in this frame
    while (idx != end && len < maxLen) {
        durations[len] = _ring[idx].duration;
        levels[len]    = _ring[idx].level;
        len++;
        idx = (idx + 1) % RF433_MAX_PULSES;
    }

    // Advance tail past the frame
    _tail  = end;
    if (_count >= len) {
        _count -= len;
    } else {
        _count = 0;
    }
    _gapFlag = false;

    return len;
}

void PulseBuffer::clear() {
    _head    = 0;
    _tail    = 0;
    _count   = 0;
    _gapFlag = false;
    _frameEnd= 0;
    memset(_ring, 0, sizeof(_ring));
}

Pulse PulseBuffer::peek(size_t index) const {
    size_t actual = (_tail + index) % RF433_MAX_PULSES;
    return _ring[actual];
}
