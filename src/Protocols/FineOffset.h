/**
 * @file FineOffset.h
 * @brief Decoder for Fine Offset WH2 / WH5 / Telldus / Ambient Weather
 *        temperature & humidity sensors.
 *
 * Protocol: Pulse Distance encoding.
 *   Sync:  ~500 µs pulse + ~9000 µs gap
 *   Bit 0: ~500 µs pulse + ~2000 µs gap
 *   Bit 1: ~500 µs pulse + ~4000 µs gap
 *   Frame: 40 bits total = 8 preamble + 4 ID-hi + 8 ID-lo + 1 battery +
 *          11 temperature (offset 400, /10) + 8 humidity
 *   CRC-8 poly 0x31 over bytes 0-3, result in byte 4.
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"

class FineOffsetDecoder : public Decoder {
public:
    const char* name() const override { return "Fine Offset WH2"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

private:
    // Timing constants (µs)
    static constexpr uint16_t MARK      = 500;
    static constexpr uint16_t SHORT_GAP = 2000;
    static constexpr uint16_t LONG_GAP  = 4000;
    static constexpr uint16_t SYNC_GAP  = 9000;
    static constexpr float    TOL       = 0.30f;

    // Decoded fields
    uint8_t  _id       = 0;
    float    _tempC    = 0.0f;
    uint8_t  _humidity = 0;
    bool     _battery  = false;
    uint8_t  _channel  = 0;
    bool     _valid    = false;

    BitStream _bits;

    /** Find sync pulse and return index of first data pulse. */
    int findSync(const uint16_t* durations, size_t count) const;
};
