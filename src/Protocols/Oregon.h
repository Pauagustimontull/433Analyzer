/**
 * @file Oregon.h
 * @brief Decoder for Oregon Scientific v2.1 temperature/humidity sensors.
 *
 * Protocol: Manchester encoding with specific preamble.
 *   Preamble: 16–24 × '1' bits (Manchester-encoded long-short pattern)
 *   Sync:     0x0A (4 bits)
 *   Data:     Nibble-reversed (LSN first), Manchester-coded
 *   Frame varies by sensor type (THGR122N, THGN132N, etc.)
 *
 * Common v2.1 layout (THGR122N):
 *   Preamble + Sync + SensorID(16) + Channel(4) + RollingCode(8) +
 *   Flags(4) + Temp(12 BCD) + Sign(4) + Humidity(8 BCD) + Checksum(8)
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"
#include "../Utils/Manchester.h"

class OregonDecoder : public Decoder {
public:
    const char* name() const override { return "Oregon Scientific v2.1"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

private:
    // Oregon v2.1 timing
    static constexpr uint16_t SHORT_PULSE = 500;   // ~488 µs (1024 Hz clock)
    static constexpr uint16_t LONG_PULSE  = 1000;  // ~976 µs
    static constexpr float    TOL         = 0.30f;

    // Decoded fields
    uint16_t _sensorType = 0;
    uint8_t  _channel    = 0;
    uint8_t  _rollingCode= 0;
    float    _tempC      = 0.0f;
    uint8_t  _humidity   = 0;
    bool     _battery    = false;
    bool     _valid      = false;
    char     _sensorName[24] = {};

    BitStream _bits;
    BitStream _nibbles;   // After nibble-reversal

    /** Find preamble (run of 1s) and sync nibble (0xA). */
    int findPreamble(const uint16_t* durations, const uint8_t* levels,
                     size_t count) const;

    /** Reverse nibble order within each byte. */
    void reverseNibbles(const BitStream& src, BitStream& dst, size_t nbits);

    /** Map sensor type code to name. */
    const char* sensorTypeName(uint16_t code) const;
};
