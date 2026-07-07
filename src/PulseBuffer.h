/**
 * @file PulseBuffer.h
 * @brief Lock-free circular buffer for storing pulse durations (µs).
 *
 * Written for ISR-safe operation on ESP32 (single-producer / single-consumer).
 * The ISR writes pulse durations; the main loop reads frames.
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include "Config.h"

/**
 * @struct Pulse
 * @brief Represents a single pulse with its duration and level.
 */
struct Pulse {
    uint16_t duration;   ///< Duration in microseconds (max ~65 ms)
    uint8_t  level;      ///< Logic level at start of pulse (0 or 1)
};

/**
 * @class PulseBuffer
 * @brief Circular ring buffer for pulse durations captured by an ISR.
 *
 * The buffer operates in two modes:
 *  1. **Continuous** – ISR pushes pulses; overflows discard oldest.
 *  2. **Frame-aware** – A gap (silence > RF433_GAP_THRESHOLD) marks the
 *     end of a transmission frame.  The consumer can call `frameReady()`
 *     to check and `extractFrame()` to copy the complete frame out.
 */
class PulseBuffer {
public:
    PulseBuffer();

    /** Called from ISR only. */
    void IRAM_ATTR push(uint16_t duration, uint8_t level);

    /** Signal that a gap was detected (called from ISR). */
    void IRAM_ATTR markGap();

    /** Number of unread pulses. */
    size_t available() const;

    /** True when at least one complete frame (terminated by gap) exists. */
    bool frameReady() const;

    /**
     * Copy the oldest complete frame into the caller-supplied arrays.
     * @param[out] durations  Array to receive durations.
     * @param[out] levels     Array to receive levels.
     * @param      maxLen     Size of the output arrays.
     * @return                Number of pulses copied, 0 if no frame ready.
     */
    size_t extractFrame(uint16_t* durations, uint8_t* levels, size_t maxLen);

    /** Discard all data. */
    void clear();

    /** Raw read access for diagnostics. */
    Pulse peek(size_t index) const;
    size_t count() const { return _count; }

private:
    Pulse    _ring[RF433_MAX_PULSES];
    volatile size_t _head = 0;         // next write position (ISR)
    volatile size_t _tail = 0;         // next read  position (main)
    volatile size_t _count = 0;
    volatile bool   _gapFlag = false;
    volatile size_t _frameEnd = 0;     // index past last pulse of frame
};
