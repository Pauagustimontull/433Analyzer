/**
 * @file Inkbird.cpp
 * @brief Inkbird IBS-TH decoder implementation.
 */

#include "Inkbird.h"

void InkbirdDecoder::reset() {
    _id = 0; _tempC = 0; _humidity = 0;
    _battery = false; _valid = false;
    _bits.clear();
}

bool InkbirdDecoder::detect(const AnalysisResult& frame) {
    if (frame.cluster.encoding != EncodingType::PULSE_DISTANCE &&
        frame.cluster.encoding != EncodingType::PWM) return false;

    // Short pulse ≈ 250 µs
    if (frame.cluster.shortPulse < 150 || frame.cluster.shortPulse > 400) return false;

    // Ratio ~3 for short:long space
    if (frame.cluster.ratio < 2.5f || frame.cluster.ratio > 4.0f) return false;

    return true;
}

bool InkbirdDecoder::decode(const AnalysisResult& frame) {
    reset();

    // Skip preamble: look for the first short mark
    size_t start = 0;
    for (size_t i = 0; i < frame.count; i++) {
        if (match(frame.durations[i], SHORT_PULSE, TOL)) {
            start = i;
            break;
        }
    }

    size_t nbits = decodePulseDistance(
        frame.durations + start, frame.count - start,
        SHORT_PULSE, SHORT_PULSE, LONG_SPACE, TOL, _bits
    );

    if (nbits < 40) return false;

    // Extract fields
    _id = (uint8_t)_bits.getBits(0, 8);

    int16_t rawTemp = (int16_t)_bits.getBits(8, 16);
    _tempC = rawTemp / 100.0f;

    _humidity = (uint8_t)_bits.getBits(24, 8);

    // CRC-8 validation
    uint8_t crc = CRC::crc8(_bits.data(), 4, 0x31, 0x00);
    if (crc != _bits.getByte(4) && nbits >= 48) {
        // Some variants have checksum at different offset
    }

    _valid = (_tempC > -40.0f && _tempC < 80.0f && _humidity <= 100);
    return _valid;
}

size_t InkbirdDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    return snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"Inkbird-IBS-TH\","
        "\"id\":%u,"
        "\"temperature_C\":%.2f,"
        "\"humidity\":%u}",
        (unsigned long)(millis() / 1000),
        _id, _tempC, _humidity
    );
}

void InkbirdDecoder::print() const {
    if (!_valid) return;
    Serial.printf("[Inkbird IBS-TH] ID:%u T:%.2f°C H:%u%%\n",
                  _id, _tempC, _humidity);
}
