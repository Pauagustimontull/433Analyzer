/**
 * @file Nexus.h
 * @brief Decoder for Nexus / Digoo / Rubicson temperature-humidity sensors.
 *
 * Protocol: Pulse Distance encoding.
 *   Sync:  ~500 µs pulse + ~4000 µs gap (repeated 4 times as preamble)
 *   Bit 0: ~500 µs pulse + ~1000 µs gap
 *   Bit 1: ~500 µs pulse + ~2000 µs gap
 *   Frame: 36 bits = 8 ID + 2 battery + 2 channel + 12 temp + 4 fixed + 8 humidity
 *   Repeated 3-6 times.
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"

class NexusDecoder : public Decoder {
public:
    const char* name() const override { return "Nexus-TH"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

private:
    static constexpr uint16_t MARK       = 500;
    static constexpr uint16_t SHORT_GAP  = 1000;
    static constexpr uint16_t LONG_GAP   = 2000;
    static constexpr uint16_t SYNC_GAP   = 4000;
    static constexpr float    TOL        = 0.30f;

    uint8_t  _id       = 0;
    float    _tempC    = 0.0f;
    uint8_t  _humidity = 0;
    bool     _battery  = false;
    uint8_t  _channel  = 0;
    bool     _valid    = false;

    BitStream _bits;

    int findSync(const uint16_t* durations, size_t count) const;
};
