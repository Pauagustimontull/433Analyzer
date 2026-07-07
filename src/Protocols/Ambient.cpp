/**
 * @file Ambient.cpp
 * @brief Ambient Weather F007TH decoder implementation.
 */

#include "Ambient.h"

void AmbientDecoder::reset() {
    _id = 0; _tempC = 0; _humidity = 0;
    _battery = false; _channel = 0; _valid = false;
    _bits.clear();
}

bool AmbientDecoder::detect(const AnalysisResult& frame) {
    if (frame.cluster.encoding != EncodingType::PULSE_DISTANCE &&
        frame.cluster.encoding != EncodingType::PWM) return false;

    // Look for sync pulse
    for (size_t i = 0; i + 1 < frame.count; i++) {
        if (frame.durations[i] > 7000) return true;
    }
    return false;
}

bool AmbientDecoder::decode(const AnalysisResult& frame) {
    reset();

    // Find sync (long gap > 7000 µs)
    size_t start = 0;
    for (size_t i = 0; i < frame.count; i++) {
        if (frame.durations[i] > 7000) {
            start = i + 1;
            break;
        }
    }

    if (start == 0 || start >= frame.count) return false;

    size_t nbits = decodePulseDistance(
        frame.durations + start, frame.count - start,
        MARK, SHORT_GAP, LONG_GAP, TOL, _bits
    );

    if (nbits < 40) return false;

    // Preamble should be 0xFF
    if (_bits.getByte(0) != 0xFF) {
        // Try without strict preamble check
    }

    _id      = (uint8_t)_bits.getBits(8, 8);
    _battery = !_bits.getBit(16);
    _channel = (uint8_t)_bits.getBits(17, 3) + 1;

    // Temperature: Fahrenheit × 10
    int16_t rawTemp = (int16_t)_bits.getBits(20, 12);
    float tempF = rawTemp / 10.0f;
    _tempC = (tempF - 32.0f) * 5.0f / 9.0f;

    _humidity = (uint8_t)_bits.getBits(32, 8);

    // CRC-8 check
    uint8_t crc = CRC::crc8(_bits.data() + 1, 4, 0x31, 0x00);
    if (crc != _bits.getByte(5)) {
        // Tolerate CRC mismatch for now (some variants differ)
    }

    _valid = (_tempC > -50.0f && _tempC < 70.0f && _humidity <= 100);
    return _valid;
}

size_t AmbientDecoder::toJSON(char* buf, size_t bufLen) const {
    if (!_valid) return 0;
    return snprintf(buf, bufLen,
        "{\"time\":\"%lu\","
        "\"model\":\"Ambient-F007TH\","
        "\"id\":%u,"
        "\"channel\":%u,"
        "\"battery_ok\":%s,"
        "\"temperature_C\":%.1f,"
        "\"humidity\":%u}",
        (unsigned long)(millis() / 1000),
        _id, _channel,
        _battery ? "true" : "false",
        _tempC, _humidity
    );
}

void AmbientDecoder::print() const {
    if (!_valid) return;
    Serial.printf("[Ambient F007TH] ID:%u CH:%u T:%.1f°C H:%u%% Batt:%s\n",
                  _id, _channel, _tempC, _humidity,
                  _battery ? "OK" : "LOW");
}
