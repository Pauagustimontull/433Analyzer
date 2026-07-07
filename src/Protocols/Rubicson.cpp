/**
 * @file Rubicson.cpp
 * @brief Rubicson 48659 decoder implementation.
 */

#include "Rubicson.h"

void RubicsonDecoder::reset() {
    _id = 0; _tempC = 0; _battery = false; _channel = 0; _valid = false;
    _bits.clear();
}

bool RubicsonDecoder::detect(const AnalysisResult& frame) {
    if (frame.cluster.encoding != EncodingType::PULSE_DISTANCE) return false;
    if (!match(frame.cluster.shortPulse, MARK, 0.40f)) return false;

    // Ratio should be ~2
    if (frame.cluster.ratio < 1.7f || frame.cluster.ratio > 2.5f) return false;

    return true;
}

bool RubicsonDecoder::decode(const AnalysisResult& frame) {
    reset();

    size_t nbits = decodePulseDistance(
        frame.durations, frame.count,
        MARK, SHORT_GAP, LONG_GAP, TOL, _bits
    );

    if (nbits < 36) return false;

    _id      = (uint8_t)_bits.getBits(0, 8);
    _battery = !_bits.getBit(8);
    _channel = (uint8_t)_bits.getBits(10, 2) + 1;

    int16_t rawTemp = (int16_t)_bits.getBits(12, 12);
    if (rawTemp & 0x800) rawTemp |= 0xF000;
    _tempC = rawTemp / 10.0f;

    // Checksum: XOR of nibbles
    uint8_t cksum = 0;
    for (size_t i = 0; i < 7; i++) {
        cksum ^= (uint8_t)_bits.getBits(i * 4, 4);
    }
    uint8_t expected = (uint8_t)_bits.getBits(32, 4);
    if (cksum != expected) return false;

    _valid = (_tempC > -50.0f && _tempC < 70.0f);
    return _valid;
}

size_t RubicsonDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    return snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"Rubicson-48659\","
        "\"id\":%u,"
        "\"channel\":%u,"
        "\"battery_ok\":%s,"
        "\"temperature_C\":%.1f}",
        (unsigned long)(millis() / 1000),
        _id, _channel,
        _battery ? "true" : "false",
        _tempC
    );
}

void RubicsonDecoder::print() const {
    if (!_valid) return;
    Serial.printf("[Rubicson 48659] ID:%u CH:%u T:%.1f°C Batt:%s\n",
                  _id, _channel, _tempC, _battery ? "OK" : "LOW");
}
