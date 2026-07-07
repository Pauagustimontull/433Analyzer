/**
 * @file Decoder.h
 * @brief Abstract decoder interface for 433 MHz protocols.
 *
 * Every protocol decoder inherits from this class.
 * The framework iterates through registered decoders calling
 * detect() then decode() on each pulse frame.
 */
#pragma once

#include <cstdint>
#include <cstddef>
#include <Arduino.h>
#include "../Analyzer/PulseAnalyzer.h"
#include "../Utils/BitStream.h"

/**
 * @class Decoder
 * @brief Abstract base class for OOK protocol decoders.
 *
 * Each decoder implements:
 *  - detect()  → Quick check if the frame matches this protocol's
 *                timing signature (pulse widths, sync pattern, etc.)
 *  - decode()  → Full bit-level decode, CRC check, data extraction.
 *  - toJSON()  → Emit rtl_433-compatible JSON string.
 */
class Decoder {
public:
    virtual ~Decoder() = default;

    /** Protocol name (for logs and JSON "model" field). */
    virtual const char* name() const = 0;

    /**
     * Quick check: does this frame's timing match our protocol?
     * Should be fast – no heavy processing.
     */
    virtual bool detect(const AnalysisResult& frame) = 0;

    /**
     * Full decode: extract bits, verify CRC, populate internal fields.
     * Only called if detect() returned true.
     * @return true if decode succeeded (valid CRC, enough data).
     */
    virtual bool decode(const AnalysisResult& frame) = 0;

    /**
     * Emit the decoded data as a JSON string (rtl_433 style).
     * @param buf     Output buffer.
     * @param bufLen  Buffer capacity.
     * @return        Number of characters written.
     */
    virtual size_t toJSON(char* buf, size_t bufLen) const = 0;

    /** Print human-readable decoded data to Serial. */
    virtual void print() const = 0;

    /** Reset decoder state for the next frame. */
    virtual void reset() {}

    // ── Static decode helpers (public for ReverseEngineer access) ────
    /**
     * Helper: Decode PWM-encoded bits.
     * Short mark = 0, Long mark = 1 (or vice versa, depending on `invert`).
     */
    static size_t decodePWM(const uint16_t* durations, size_t count,
                            uint16_t shortRef, uint16_t longRef,
                            float tolerance, BitStream& bits,
                            bool invert = false);

    /**
     * Helper: Decode Pulse-Distance encoded bits.
     * Fixed mark, short space = 0, long space = 1.
     */
    static size_t decodePulseDistance(const uint16_t* durations, size_t count,
                                     uint16_t markRef, uint16_t shortSpace,
                                     uint16_t longSpace, float tolerance,
                                     BitStream& bits, bool invert = false);

    /**
     * Helper: Check if a duration matches a reference within tolerance.
     */
    static bool match(uint16_t val, uint16_t ref, float tolerance) {
        float lo = ref * (1.0f - tolerance);
        float hi = ref * (1.0f + tolerance);
        return (val >= lo && val <= hi);
    }
};
