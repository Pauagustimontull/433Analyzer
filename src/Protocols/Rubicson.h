/**
 * @file Rubicson.h
 * @brief Decoder for Rubicson 48659 temperature sensors.
 *
 * Protocol: Pulse Distance encoding.
 *   Bit 0: ~500 µs mark + ~1000 µs space
 *   Bit 1: ~500 µs mark + ~2000 µs space
 *   Frame: 36 bits = 8 ID + 4 flags + 12 temp + 4 unknown + 8 checksum
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"

class RubicsonDecoder : public Decoder {
public:
    const char* name() const override { return "Rubicson-48659"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

private:
    static constexpr uint16_t MARK       = 500;
    static constexpr uint16_t SHORT_GAP  = 1000;
    static constexpr uint16_t LONG_GAP   = 2000;
    static constexpr float    TOL        = 0.30f;

    uint8_t _id    = 0;
    float   _tempC = 0.0f;
    bool    _battery = false;
    uint8_t _channel = 0;
    bool    _valid = false;

    BitStream _bits;
};
