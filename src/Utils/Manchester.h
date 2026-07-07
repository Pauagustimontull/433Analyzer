/**
 * @file Manchester.h
 * @brief Manchester and Differential Manchester decoding utilities.
 *
 * Converts pulse durations into a BitStream by interpreting
 * short/long pulse patterns according to Manchester conventions.
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include "BitStream.h"

namespace Manchester {

    /**
     * Decode IEEE 802.3 Manchester encoding.
     * High→Low = 1, Low→High = 0.
     *
     * @param durations  Array of pulse durations (µs).
     * @param levels     Array of logic levels (0/1).
     * @param count      Number of pulses.
     * @param shortPulse Expected short pulse duration (µs).
     * @param tolerance  Allowed deviation ratio (e.g. 0.3 = ±30%).
     * @param[out] bits  Output BitStream.
     * @return           Number of bits decoded, or 0 on failure.
     */
    size_t decode(const uint16_t* durations, const uint8_t* levels,
                  size_t count, uint16_t shortPulse, float tolerance,
                  BitStream& bits);

    /**
     * Decode Differential Manchester encoding.
     * Transition at bit boundary = 0, no transition = 1.
     */
    size_t decodeDifferential(const uint16_t* durations, const uint8_t* levels,
                              size_t count, uint16_t shortPulse, float tolerance,
                              BitStream& bits);

}  // namespace Manchester
