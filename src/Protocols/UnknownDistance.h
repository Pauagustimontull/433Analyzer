/**
 * @file UnknownDistance.h
 * @brief Automatic inference decoder for unknown Pulse Distance signals.
 */
#pragma once

#include "../Decoder/Decoder.h"
#include "../Utils/CRC.h"

class UnknownDistanceDecoder : public Decoder {
public:
    const char* name() const override { return "Unknown-PulseDistance"; }

    bool detect(const AnalysisResult& frame) override;
    bool decode(const AnalysisResult& frame) override;
    size_t toJSON(char* buf, size_t bufLen) const override;
    void print() const override;
    void reset() override;

private:
    BitStream _bits;
    bool      _valid    = false;
    size_t    _bitCount = 0;
    uint32_t  _signature = 0;
    uint8_t   _possibleId = 0;
    int       _possibleTemp = -999;
    int       _possibleHum  = -1;
    bool      _crcOk   = false;
    uint8_t   _crcMethod = 0;

    bool tryCRC(const uint8_t* data, size_t len);
    void inferFields();
};
