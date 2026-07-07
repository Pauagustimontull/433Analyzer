/**
 * @file LaCrosse.h
 * @brief Decoder for LaCrosse TX141-Bv2/3 temperature-humidity sensors.
 *
 * Protocol: PWM encoding.
 *   Sync:  Long pulse ~1400 µs
 *   Bit 0: ~250 µs mark + ~1300 µs space
 *   Bit 1: ~1300 µs mark + ~250 µs space
 *   Frame: 40 bits = 8 preamble + 4 type + 7 ID + 1 battery +
 *          1 test + 12 temp (offset 500, /10) + 4 reserved + 8 CRC
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"

class LaCrosseDecoder : public Decoder {
public:
    const char* name() const override { return "LaCrosse-TX141"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

private:
    static constexpr uint16_t SHORT_PULSE = 250;
    static constexpr uint16_t LONG_PULSE  = 1300;
    static constexpr float    TOL         = 0.30f;

    uint8_t  _id       = 0;
    float    _tempC    = 0.0f;
    uint8_t  _humidity = 0;
    bool     _battery  = false;
    bool     _valid    = false;

    BitStream _bits;
};
