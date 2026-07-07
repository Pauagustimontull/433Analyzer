/**
 * @file Inkbird.h
 * @brief Decoder for Inkbird IBS-TH1/TH2 temperature-humidity sensors.
 *
 * Protocol: Pulse Distance encoding.
 *   Preamble: 8 long marks (~4000 µs)
 *   Bit 0: ~250 µs mark + ~250 µs space
 *   Bit 1: ~250 µs mark + ~750 µs space
 *   Frame: 56 bits = 16 preamble + 8 ID + 16 temp + 8 humidity + 8 CRC
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"

class InkbirdDecoder : public Decoder {
public:
    const char* name() const override { return "Inkbird-IBS-TH"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

private:
    static constexpr uint16_t SHORT_PULSE = 250;
    static constexpr uint16_t LONG_SPACE  = 750;
    static constexpr float    TOL         = 0.30f;

    uint8_t  _id       = 0;
    float    _tempC    = 0.0f;
    uint8_t  _humidity = 0;
    bool     _battery  = false;
    bool     _valid    = false;

    BitStream _bits;
};
