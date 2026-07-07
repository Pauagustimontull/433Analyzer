/**
 * @file Decoder.cpp
 * @brief Decoder base class – shared helper implementations.
 */

#include "Decoder.h"
#include <cmath>

size_t Decoder::decodePWM(const uint16_t* durations, size_t count,
                          uint16_t shortRef, uint16_t longRef,
                          float tolerance, BitStream& bits,
                          bool invert) {
    bits.clear();

    // PWM: data is in the mark (even indices), space is fixed.
    // We decode pairs: durations[i] = mark, durations[i+1] = space.
    for (size_t i = 0; i + 1 < count; i += 2) {
        uint16_t mark = durations[i];

        if (match(mark, shortRef, tolerance)) {
            bits.addBit(invert ? 1 : 0);
        } else if (match(mark, longRef, tolerance)) {
            bits.addBit(invert ? 0 : 1);
        } else {
            // Unrecognised mark – stop
            break;
        }
    }

    return bits.bitCount();
}

size_t Decoder::decodePulseDistance(const uint16_t* durations, size_t count,
                                   uint16_t markRef, uint16_t shortSpace,
                                   uint16_t longSpace, float tolerance,
                                   BitStream& bits, bool invert) {
    bits.clear();

    // Pulse Distance: mark is fixed, data is in the space.
    // Pairs: durations[i] = mark, durations[i+1] = space.
    for (size_t i = 0; i + 1 < count; i += 2) {
        uint16_t mark  = durations[i];
        uint16_t space = durations[i + 1];

        // Verify mark is roughly correct
        if (!match(mark, markRef, tolerance)) break;

        if (match(space, shortSpace, tolerance)) {
            bits.addBit(invert ? 1 : 0);
        } else if (match(space, longSpace, tolerance)) {
            bits.addBit(invert ? 0 : 1);
        } else {
            break;
        }
    }

    return bits.bitCount();
}
