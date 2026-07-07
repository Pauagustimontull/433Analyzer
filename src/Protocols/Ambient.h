/**
 * @file Ambient.h
 * @brief Decoder for Ambient Weather F007TH temperature-humidity sensors.
 *
 * Protocol: PWM encoding.
 *   Preamble: ~5 × (600 µs mark + 600 µs space)
 *   Sync:     600 µs mark + 1500 µs space
 *   Bit 0:    600 µs mark + 400 µs space  (short space)
 *   Bit 1:    600 µs mark + 200 µs space  (very short space)
 *   Actually inverted: Manchester-like.
 *
 *   Actual: Pulse Distance variant.
 *   Bit 0: ~200 µs mark + ~2000 µs space
 *   Bit 1: ~200 µs mark + ~4000 µs space
 *   Frame: 56 bits = 8 preamble + 8 ID + 8 battery+channel + 12 temp + 8 humidity + 8 CRC + 4 trailer
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"

class AmbientDecoder : public Decoder {
public:
    const char* name() const override { return "Ambient-F007TH"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

private:
    static constexpr uint16_t MARK       = 500;
    static constexpr uint16_t SHORT_GAP  = 1000;
    static constexpr uint16_t LONG_GAP   = 2000;
    static constexpr uint16_t SYNC_GAP   = 8000;
    static constexpr float    TOL        = 0.30f;

    uint8_t  _id       = 0;
    float    _tempC    = 0.0f;
    uint8_t  _humidity = 0;
    bool     _battery  = false;
    uint8_t  _channel  = 0;
    bool     _valid    = false;

    BitStream _bits;
};
