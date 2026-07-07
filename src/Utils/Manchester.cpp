/**
 * @file Manchester.cpp
 * @brief Manchester decoding implementations.
 */

#include "Manchester.h"
#include <cmath>

namespace Manchester {

static inline bool isShort(uint16_t d, uint16_t ref, float tol) {
    float lo = ref * (1.0f - tol);
    float hi = ref * (1.0f + tol);
    return (d >= lo && d <= hi);
}

static inline bool isLong(uint16_t d, uint16_t ref, float tol) {
    float lo = ref * 2.0f * (1.0f - tol);
    float hi = ref * 2.0f * (1.0f + tol);
    return (d >= lo && d <= hi);
}

size_t decode(const uint16_t* durations, const uint8_t* levels,
              size_t count, uint16_t shortPulse, float tolerance,
              BitStream& bits) {
    bits.clear();
    if (count < 4) return 0;

    /*
     * Manchester: each bit period = 2 × shortPulse.
     * A "long" pulse (≈ 2×short) represents a bit boundary with a
     * transition.  Two consecutive "short" pulses also represent
     * one bit period.
     *
     * IEEE 802.3 convention:
     *   High→Low transition in the middle of a bit = 1
     *   Low→High transition in the middle of a bit = 0
     */
    size_t i = 0;
    while (i < count) {
        if (isLong(durations[i], shortPulse, tolerance)) {
            // One long pulse = one bit.
            // The level BEFORE the mid-transition determines the bit value.
            bits.addBit(levels[i] ? 0 : 1);
            i++;
        } else if (isShort(durations[i], shortPulse, tolerance)) {
            // Two short pulses = one bit.
            if (i + 1 >= count) break;
            if (!isShort(durations[i + 1], shortPulse, tolerance)) break;

            bits.addBit(levels[i] ? 0 : 1);
            i += 2;
        } else {
            break;   // unrecognised duration – stop
        }
    }

    return bits.bitCount();
}

size_t decodeDifferential(const uint16_t* durations, const uint8_t* levels,
                          size_t count, uint16_t shortPulse, float tolerance,
                          BitStream& bits) {
    bits.clear();
    if (count < 4) return 0;

    /*
     * Differential Manchester:
     *   Transition at start of bit period = 0
     *   No transition at start = 1
     * There is ALWAYS a mid-bit transition (clock).
     */
    size_t i = 0;
    bool lastLevel = levels[0];

    while (i < count) {
        if (isLong(durations[i], shortPulse, tolerance)) {
            // Long pulse spans both half-bits → transition at boundary
            bits.addBit(0);
            lastLevel = !lastLevel;
            i++;
        } else if (isShort(durations[i], shortPulse, tolerance)) {
            if (i + 1 >= count) break;
            if (!isShort(durations[i + 1], shortPulse, tolerance)) break;

            // Two short pulses = no transition at boundary → bit 1
            bits.addBit(1);
            i += 2;
        } else {
            break;
        }
    }

    return bits.bitCount();
}

}  // namespace Manchester
